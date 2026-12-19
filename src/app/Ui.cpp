#include "Ui.h"

#include <commdlg.h>

#include <imgui.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>

#include "AppState.h"
#include "Theme.h"
#include "audio/AudioDevice.h"
#include "capture/RegionSelector.h"
#include "capture/WindowEnumerator.h"
#include "common/LogSink.h"
#include "common/StringUtil.h"
#include "recorder/Recorder.h"
#include "recorder/RecorderConfig.h"

namespace {
void AddLog(UiContext& ctx, const char* fmt, ...)
{
    char buf[1024] = {};
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    ctx.state->logs.emplace_back(buf);
    if (ctx.state->logs.size() > 500) ctx.state->logs.erase(ctx.state->logs.begin());
}

void PumpLogs(UiContext& ctx)
{
    std::string line;
    while (ctx.logSink->Pop(line)) AddLog(ctx, "%s", line.c_str());
}

void DeviceCombo(const char* label, const std::vector<AudioDeviceInfo>& devices, int& index)
{
    const char* preview = (index >= 0 && index < static_cast<int>(devices.size()))
        ? devices[index].name.c_str() : "";
    if (ImGui::BeginCombo(label, preview))
    {
        for (int i = 0; i < static_cast<int>(devices.size()); ++i)
        {
            bool selected = (i == index);
            if (ImGui::Selectable(devices[i].name.c_str(), selected)) index = i;
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
}

void ChooseOutputFile(UiContext& ctx)
{
    AppState& state = *ctx.state;
    wchar_t file[MAX_PATH] = {};
    std::wstring current = Utf8ToWide(state.outputPath);
    wcsncpy_s(file, MAX_PATH, current.c_str(), MAX_PATH - 1);

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = ctx.hwnd;
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"MP4 视频\0*.mp4\0所有文件\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = L"mp4";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetSaveFileNameW(&ofn))
    {
        std::wstring result = file;
        if (result.size() < 4 || result.substr(result.size() - 4) != L".mp4")
            result += L".mp4";
        std::string utf8 = WideToUtf8(result);
        std::snprintf(state.outputPath, sizeof(state.outputPath), "%s", utf8.c_str());
    }
}

void ChooseFfmpegFile(UiContext& ctx)
{
    AppState& state = *ctx.state;
    wchar_t file[MAX_PATH] = {};
    std::wstring current = Utf8ToWide(state.ffmpegPath);
    wcsncpy_s(file, MAX_PATH, current.c_str(), MAX_PATH - 1);

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = ctx.hwnd;
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"ffmpeg 可执行文件\0ffmpeg.exe\0可执行文件\0*.exe\0所有文件\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = L"exe";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameW(&ofn))
    {
        std::string utf8 = WideToUtf8(file);
        std::snprintf(state.ffmpegPath, sizeof(state.ffmpegPath), "%s", utf8.c_str());
    }
}

void StartRecording(UiContext& ctx)
{
    AppState& state = *ctx.state;
    if (ctx.recorder->IsRunning()) return;

    RecorderConfig cfg;
    cfg.mode = static_cast<RecorderConfig::Mode>(state.mode);
    if (state.mode == 0)
    {
        // 全屏模式：默认捕获整个虚拟桌面（所有显示器合并），也可指定单个显示器。
        if (state.monitorIndex >= 0 &&
            state.monitorIndex < static_cast<int>(ctx.monitors->size()))
        {
            const RECT& r = (*ctx.monitors)[state.monitorIndex].rect;
            cfg.regionX = r.left;
            cfg.regionY = r.top;
            cfg.regionW = static_cast<int>(r.right - r.left);
            cfg.regionH = static_cast<int>(r.bottom - r.top);
        }
        else
        {
            cfg.regionX = GetSystemMetrics(SM_XVIRTUALSCREEN);
            cfg.regionY = GetSystemMetrics(SM_YVIRTUALSCREEN);
            cfg.regionW = GetSystemMetrics(SM_CXVIRTUALSCREEN);
            cfg.regionH = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        }
    }
    else
    {
        cfg.regionX = state.regionX;
        cfg.regionY = state.regionY;
        cfg.regionW = state.regionW;
        cfg.regionH = state.regionH;
    }
    cfg.fps = state.fps;
    cfg.drawMouse = state.drawMouse;
    cfg.crf = state.crf;
    cfg.systemAudio = state.systemAudio;
    cfg.microphone = state.microphone;
    cfg.ffmpegPath = state.ffmpegPath;
    cfg.outputPath = state.outputPath;

    if (state.systemAudio && state.outputDevice > 0 &&
        state.outputDevice < static_cast<int>(ctx.outputDevices->size()))
        cfg.systemDeviceId = (*ctx.outputDevices)[state.outputDevice].id;
    if (state.microphone && state.inputDevice > 0 &&
        state.inputDevice < static_cast<int>(ctx.inputDevices->size()))
        cfg.micDeviceId = (*ctx.inputDevices)[state.inputDevice].id;

    if (state.mode == 2)
    {
        if (!ctx.windows || ctx.windows->empty() || state.windowIndex < 0 ||
            state.windowIndex >= static_cast<int>(ctx.windows->size()))
        {
            AddLog(ctx, "请先选择要录制的窗口。");
            return;
        }
        const WindowInfo& target = (*ctx.windows)[state.windowIndex];
        if (!IsWindow(target.hwnd))
        {
            AddLog(ctx, "目标窗口已关闭，请刷新窗口列表后重试。");
            return;
        }
        cfg.window = target.hwnd;
    }

    if (state.outputPath[0] == '\0')
    {
        AddLog(ctx, "请先设置输出文件路径。");
        return;
    }

    if (!ctx.recorder->Start(cfg)) AddLog(ctx, "录制启动失败，请检查 ffmpeg 路径与参数。");
}
} // namespace

void UiRefreshDevices(UiContext& ctx)
{
    AppState& state = *ctx.state;
    // render=true 对应播放/输出设备，false 对应采集/输入设备。
    *ctx.outputDevices = EnumAudioDevices(true);
    *ctx.inputDevices = EnumAudioDevices(false);
    if (state.outputDevice >= static_cast<int>(ctx.outputDevices->size())) state.outputDevice = 0;
    if (state.inputDevice >= static_cast<int>(ctx.inputDevices->size())) state.inputDevice = 0;
    AddLog(ctx, "已刷新音频设备：输出 %d 个，输入 %d 个。",
        static_cast<int>(ctx.outputDevices->size()), static_cast<int>(ctx.inputDevices->size()));
}

void UiRefreshMonitors(UiContext& ctx)
{
    AppState& state = *ctx.state;
    *ctx.monitors = EnumMonitors();
    if (state.monitorIndex >= static_cast<int>(ctx.monitors->size()))
        state.monitorIndex = -1;
    AddLog(ctx, "已刷新显示器：%d 个。", static_cast<int>(ctx.monitors->size()));
}

void UiRefreshWindows(UiContext& ctx)
{
    AppState& state = *ctx.state;
    *ctx.windows = EnumCapturableWindows();
    if (state.windowIndex >= static_cast<int>(ctx.windows->size())) state.windowIndex = 0;
    AddLog(ctx, "已刷新窗口列表：%d 个。", static_cast<int>(ctx.windows->size()));
}

void UiDraw(UiContext& ctx)
{
    AppState& state = *ctx.state;
    PumpLogs(ctx);
    const bool running = ctx.recorder->IsRunning();

    // 主面板始终铺满 Win32 客户区，随外层窗口缩放。
    const ImVec2 displaySize = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(displaySize);
    ImGui::Begin("录屏工具", nullptr,
        ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
    Theme::DrawBackdrop();

    if (ImGui::BeginMenuBar())
    {
        if (ImGui::BeginMenu("文件"))
        {
            if (ImGui::MenuItem("退出")) DestroyWindow(ctx.hwnd);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("视图"))
        {
            ImGui::MenuItem("运行日志", nullptr, &state.showLogPanel);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("帮助"))
        {
            if (ImGui::MenuItem("关于")) state.showAboutPanel = true;
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }
    Theme::TopStatus("SCREEN RECORDER // CAPTURE CONSOLE", running ? "[ REC ]" : "[ IDLE ]");

    // 控制区约束在左侧固定宽度内，右侧留给日志面板，避免控件被浮动面板遮挡。
    const float controlWidth = std::clamp(displaySize.x * 0.42f, 400.0f, 560.0f);
    // 预留底部操作区高度，避免按钮被滚动区域裁剪。
    ImGui::BeginChild("Controls", ImVec2(controlWidth, -72.0f), false);

    if (running) ImGui::BeginDisabled();

    Theme::SectionHeader("采集范围");
    ImGui::RadioButton("全屏", &state.mode, 0);
    ImGui::SameLine();
    ImGui::RadioButton("自定义区域", &state.mode, 1);
    ImGui::SameLine();
    ImGui::RadioButton("指定窗口", &state.mode, 2);

    ImGui::Spacing();
    if (state.mode == 0)
    {
        // 显示器选择：-1 表示合并所有显示器（虚拟桌面）。
        std::string preview = "所有显示器（合并）";
        if (state.monitorIndex >= 0 &&
            state.monitorIndex < static_cast<int>(ctx.monitors->size()))
            preview = (*ctx.monitors)[state.monitorIndex].name;
        ImGui::SetNextItemWidth(240.0f);
        if (ImGui::BeginCombo("录制显示器", preview.c_str()))
        {
            const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
            const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
            char allLabel[96] = {};
            std::snprintf(allLabel, sizeof(allLabel), "所有显示器（合并）%dx%d", vw, vh);
            if (ImGui::Selectable(allLabel, state.monitorIndex == -1))
                state.monitorIndex = -1;
            if (state.monitorIndex == -1) ImGui::SetItemDefaultFocus();
            for (int i = 0; i < static_cast<int>(ctx.monitors->size()); ++i)
            {
                const bool selected = (state.monitorIndex == i);
                if (ImGui::Selectable((*ctx.monitors)[i].name.c_str(), selected))
                    state.monitorIndex = i;
                if (selected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (Theme::GhostButton("刷新")) UiRefreshMonitors(ctx);
        ImGui::TextDisabled("“所有显示器”会把多块屏幕合成一个画面；也可只录单块显示器。");
    }
    else if (state.mode == 1)
    {
        ImGui::TextUnformatted("区域坐标（虚拟屏幕）");
        ImGui::InputInt("X", &state.regionX);
        ImGui::InputInt("Y", &state.regionY);
        ImGui::InputInt("宽度", &state.regionW);
        ImGui::InputInt("高度", &state.regionH);
        if (Theme::GhostButton("鼠标框选"))
        {
            RECT rect{};
            if (SelectScreenRegion(ctx.hwnd, rect))
            {
                state.regionX = rect.left;
                state.regionY = rect.top;
                state.regionW = static_cast<int>(rect.right - rect.left);
                state.regionH = static_cast<int>(rect.bottom - rect.top);
                AddLog(ctx, "已选择区域：%d,%d %dx%d", state.regionX, state.regionY,
                    state.regionW, state.regionH);
            }
            else
            {
                AddLog(ctx, "区域选择已取消或区域过小。");
            }
        }
        if (state.regionW % 2 != 0 || state.regionH % 2 != 0)
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "宽高会自动调整为偶数以兼容 H.264。");
    }
    else
    {
        // 每个条目携带窗口句柄与客户区尺寸；同名窗口（如 Electron 应用）以尺寸区分。
        auto windowLabel = [](const WindowInfo& w)
        {
            return w.title + "  (" + std::to_string(w.width) + "×" + std::to_string(w.height) + ")";
        };
        const bool hasSelection = !ctx.windows->empty() && state.windowIndex >= 0 &&
            state.windowIndex < static_cast<int>(ctx.windows->size());
        const std::string preview = hasSelection ? windowLabel((*ctx.windows)[state.windowIndex]) : "";
        ImGui::SetNextItemWidth(270.0f);
        if (ImGui::BeginCombo("窗口", preview.c_str()))
        {
            for (int i = 0; i < static_cast<int>(ctx.windows->size()); ++i)
            {
                const std::string label = windowLabel((*ctx.windows)[i]);
                const bool selected = (i == state.windowIndex);
                if (ImGui::Selectable(label.c_str(), selected))
                    state.windowIndex = i;
                if (selected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (Theme::GhostButton("刷新")) UiRefreshWindows(ctx);
        ImGui::TextDisabled("按窗口句柄抓客户区，被遮挡也能录；最小化时会自动还原。");
    }

    ImGui::Spacing();
    Theme::SectionHeader("录制参数");
    ImGui::SliderInt("帧率", &state.fps, 10, 60);
    ImGui::SliderInt("画质 (CRF)", &state.crf, 18, 30);
    ImGui::Checkbox("显示鼠标指针", &state.drawMouse);

    ImGui::Spacing();
    Theme::SectionHeader("音频");
    ImGui::Checkbox("录制系统声音", &state.systemAudio);
    if (state.systemAudio) DeviceCombo("输出设备", *ctx.outputDevices, state.outputDevice);
    ImGui::Checkbox("录制麦克风", &state.microphone);
    if (state.microphone) DeviceCombo("输入设备", *ctx.inputDevices, state.inputDevice);

    ImGui::Spacing();
    Theme::SectionHeader("输出");
    ImGui::InputText("##OutputPath", state.outputPath, IM_ARRAYSIZE(state.outputPath));
    ImGui::SameLine();
    if (Theme::GhostButton("选择...")) ChooseOutputFile(ctx);

    ImGui::Spacing();
    Theme::SectionHeader("ffmpeg 可执行文件");
    ImGui::InputText("##FfmpegPath", state.ffmpegPath, IM_ARRAYSIZE(state.ffmpegPath));
    ImGui::SameLine();
    if (Theme::GhostButton("浏览...")) ChooseFfmpegFile(ctx);
    const std::wstring ffmpegWide = Utf8ToWide(state.ffmpegPath);
    const DWORD ffmpegAttr = GetFileAttributesW(ffmpegWide.c_str());
    const bool ffmpegFound = ffmpegAttr != INVALID_FILE_ATTRIBUTES &&
        (ffmpegAttr & FILE_ATTRIBUTE_DIRECTORY) == 0;
    Theme::StatusText(ffmpegFound, ffmpegFound ? "已找到 ffmpeg" : "未找到 ffmpeg，请指定正确路径");

    if (running) ImGui::EndDisabled();
    ImGui::EndChild();

    Theme::Divider();
    if (!running)
    {
        if (Theme::PrimaryButton("开始录制", ImVec2(150, 40))) StartRecording(ctx);
    }
    else
    {
        if (Theme::DangerButton("停止录制", ImVec2(150, 40))) ctx.recorder->Stop();
        ImGui::SameLine();
        ImGui::PushFont(Theme::MonoFont());
        ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.44f, 1.0f), "T+%.1fs", ctx.recorder->ElapsedSeconds());
        ImGui::PopFont();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("输出：%s", state.outputPath);
    ImGui::End();

    // 独立面板：运行日志。可在客户区内拖动、调整大小、折叠或关闭。
    if (state.showLogPanel)
    {
        ImGui::SetNextWindowPos(ImVec2(controlWidth + 24.0f, 40.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(std::max(360.0f, displaySize.x - controlWidth - 48.0f),
            std::max(240.0f, displaySize.y - 80.0f)), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("运行日志", &state.showLogPanel, ImGuiWindowFlags_NoCollapse))
        {
            ImGui::Checkbox("自动滚动", &state.autoScroll);
            ImGui::SameLine();
            if (Theme::GhostButton("清空日志")) state.logs.clear();
            ImGui::BeginChild("LogView", ImVec2(0, 0), true, ImGuiWindowFlags_HorizontalScrollbar);
            for (const auto& line : state.logs) ImGui::TextUnformatted(line.c_str());
            if (state.autoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 12.0f)
                ImGui::SetScrollHereY(1.0f);
            ImGui::EndChild();
        }
        ImGui::End();
    }

    // 独立面板：关于。由菜单打开，验证多窗口机制。
    if (state.showAboutPanel)
    {
        ImGui::SetNextWindowPos(ImVec2(displaySize.x * 0.5f, displaySize.y * 0.5f),
            ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::Begin("关于", &state.showAboutPanel,
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::TextUnformatted("ScreenRecorder");
        ImGui::Separator();
        ImGui::TextUnformatted("界面：Dear ImGui + Win32 + DirectX 11");
        ImGui::TextUnformatted("视频：gdigrab + libx264 (H.264)");
        ImGui::TextUnformatted("音频：WASAPI 环回 + 麦克风，WAV 采集后与视频混流");
        ImGui::Separator();
        ImGui::TextUnformatted("许可证：MIT");
        ImGui::TextDisabled("https://github.com/hujianhua/ScreenRecorder");
        ImGui::End();
    }
}
