// ScreenRecorder - Windows 屏幕录制工具
// 界面：Dear ImGui + Win32 + DirectX 11
// 视频：ffmpeg gdigrab + libx264；音频：WASAPI 环回 + 麦克风混音后经管道送入 ffmpeg

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <imgui.h>
#include <backends/imgui_impl_win32.h>
#include <backends/imgui_impl_dx11.h>

#include <string>
#include <vector>

#include "app/AppState.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "audio/AudioDevice.h"
#include "common/LogSink.h"
#include "platform/RenderWindow.h"
#include "recorder/Recorder.h"

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow)
{
    HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    RenderWindow& window = RenderWindow::Instance();
    if (!window.Create(hInstance, nCmdShow, L"ScreenRecorder", 1180, 760))
    {
        if (co == S_OK) CoUninitialize();
        return 1;
    }
    if (!window.InitDevice())
    {
        window.Shutdown();
        if (co == S_OK) CoUninitialize();
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    Theme::Apply();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImFontConfig fontCfg;
    fontCfg.FontNo = 0;
    io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\msyh.ttc", 18.0f, &fontCfg,
        io.Fonts->GetGlyphRangesChineseSimplifiedCommon());

    // 等宽字体用于 HUD 读数；缺失时回退到默认字体。
    ImFont* monoFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\consola.ttf", 17.0f);
    if (!monoFont) monoFont = io.Fonts->Fonts[0];
    Theme::SetMonoFont(monoFont);

    ImGui_ImplWin32_Init(window.Handle());
    ImGui_ImplDX11_Init(window.Device(), window.Context());

    LogSink logSink;
    Recorder recorder(logSink);
    AppState state;

    std::vector<AudioDeviceInfo> outputDevices;
    std::vector<AudioDeviceInfo> inputDevices;
    std::vector<std::string> windowTitles;
    std::vector<MonitorInfo> monitors;

    UiContext ctx;
    ctx.logSink = &logSink;
    ctx.recorder = &recorder;
    ctx.state = &state;
    ctx.hwnd = window.Handle();
    ctx.outputDevices = &outputDevices;
    ctx.inputDevices = &inputDevices;
    ctx.windowTitles = &windowTitles;
    ctx.monitors = &monitors;

    UiRefreshDevices(ctx);
    UiRefreshMonitors(ctx);
    UiRefreshWindows(ctx);
    state.logs.push_back("就绪。建议先设置输出路径，再开始录制。");

    bool done = false;
    while (!done)
    {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        if (window.ShouldSkipFrame()) continue;
        window.ProcessResize();

        window.BeginFrame();
        UiDraw(ctx);
        window.EndFrame();
    }

    recorder.Stop();

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    window.Shutdown();
    if (co == S_OK) CoUninitialize();
    return 0;
}
