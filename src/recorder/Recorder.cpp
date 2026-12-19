#include "Recorder.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "audio/AudioMixer.h"
#include "audio/WasapiCapture.h"
#include "common/StringUtil.h"
#include "ffmpeg/CommandBuilder.h"

namespace {
// PrintWindow(PW_RENDERFULLCONTENT) 抓帧器：把整窗渲染到 32bpp 顶向下 DIB（BGRA 行序）。
class FrameGrabber
{
public:
    ~FrameGrabber() { Release(); }

    bool Init(int winWidth, int winHeight)
    {
        memDC = CreateCompatibleDC(nullptr);
        if (!memDC) return false;

        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = winWidth;
        bmi.bmiHeader.biHeight = -winHeight; // 负数：顶向下，行序与 BGRA rawvideo 一致
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        void* pixels = nullptr;
        dib = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &pixels, nullptr, 0);
        if (!dib || !pixels) return false;
        bits = static_cast<BYTE*>(pixels);
        oldBitmap = static_cast<HBITMAP>(SelectObject(memDC, dib));
        return true;
    }

    bool Grab(HWND hwnd)
    {
        if (!memDC || !IsWindow(hwnd) || IsIconic(hwnd)) return false;
        // PW_RENDERFULLCONTENT = 2：抓取 DWM 合成后的完整内容，被遮挡时也能拿到画面。
        return PrintWindow(hwnd, memDC, 2) != FALSE;
    }

    void Release()
    {
        if (memDC)
        {
            if (oldBitmap) SelectObject(memDC, oldBitmap);
            DeleteDC(memDC);
            memDC = nullptr;
        }
        if (dib) { DeleteObject(dib); dib = nullptr; }
        bits = nullptr;
        oldBitmap = nullptr;
    }

    HDC memDC = nullptr;
    HBITMAP oldBitmap = nullptr;
    HBITMAP dib = nullptr;
    BYTE* bits = nullptr;
};
} // namespace

// ---------------- 音频引擎（系统环回 + 麦克风 → WAV 文件） ----------------
class Recorder::AudioEngine
{
public:
    AudioEngine(const std::string& wavPath, LogSink& log)
        : mixer(std::make_shared<AudioMixer>(wavPath, log)), log(log) {}

    bool Ok() const { return mixer->Ok(); }

    void Start(const RecorderConfig& cfg)
    {
        if (cfg.systemAudio)
            captures.push_back(std::make_unique<WasapiCapture>(
                0, cfg.systemDeviceId, true, 1.0f, mixer, log));
        if (cfg.microphone)
            captures.push_back(std::make_unique<WasapiCapture>(
                1, cfg.micDeviceId, false, 0.9f, mixer, log));

        for (auto& c : captures) c->Start();
        mixerThread = std::thread([this] { mixer->Run(); });
    }

    void Stop()
    {
        for (auto& c : captures) c->Stop();
        mixer->Stop();
        if (mixerThread.joinable()) mixerThread.join();
        captures.clear();
    }

private:
    std::shared_ptr<AudioMixer> mixer;
    LogSink& log;
    std::vector<std::unique_ptr<WasapiCapture>> captures;
    std::thread mixerThread;
};

// ---------------- Recorder ----------------
Recorder::Recorder(LogSink& log) : log(log) {}

Recorder::~Recorder()
{
    Stop();
}

bool Recorder::Start(const RecorderConfig& cfg)
{
    if (running.load()) return false;

    const std::wstring ffmpegWide = Utf8ToWide(cfg.ffmpegPath);
    const DWORD attr = GetFileAttributesW(ffmpegWide.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY))
    {
        log.Push("[错误] 找不到 ffmpeg：" + cfg.ffmpegPath);
        return false;
    }

    ffmpegPath = cfg.ffmpegPath;
    outputPath = cfg.outputPath;
    videoTempPath = cfg.outputPath + ".video.tmp.mp4";
    audioTempPath = cfg.outputPath + ".audio.tmp.wav";
    hasAudio = cfg.systemAudio || cfg.microphone;

    // 清理上次异常退出可能遗留的临时文件。
    const std::wstring videoWide = Utf8ToWide(videoTempPath);
    const std::wstring audioWide = Utf8ToWide(audioTempPath);
    DeleteFileW(videoWide.c_str());
    DeleteFileW(audioWide.c_str());

    // 指定窗口模式：按窗口句柄解析客户区几何与偏移（ffmpeg 只接收原始帧，不再按标题找窗口）。
    windowMode = (cfg.mode == RecorderConfig::Mode::Window);
    if (windowMode)
    {
        const HWND hwnd = cfg.window;
        if (!hwnd || !IsWindow(hwnd))
        {
            log.Push("[错误] 目标窗口不存在，请刷新窗口列表后重试。");
            return false;
        }
        if (IsIconic(hwnd))
        {
            // 最小化的窗口没有可抓取的画面：先尝试还原，再继续。
            log.Push("[提示] 目标窗口处于最小化状态，正在还原窗口...");
            ShowWindowAsync(hwnd, SW_RESTORE);
            for (int i = 0; i < 20 && IsIconic(hwnd); ++i) Sleep(50);
            if (IsIconic(hwnd))
            {
                log.Push("[错误] 目标窗口已最小化且无法还原，请先手动还原窗口再录制。");
                return false;
            }
            Sleep(150); // 等窗口完成还原后的首次绘制
        }
        RECT wr{};
        RECT cr{};
        if (!GetWindowRect(hwnd, &wr) || !GetClientRect(hwnd, &cr))
        {
            log.Push("[错误] 无法读取目标窗口尺寸。");
            return false;
        }
        const int winW = static_cast<int>(wr.right - wr.left);
        const int winH = static_cast<int>(wr.bottom - wr.top);
        const int clientW = static_cast<int>(cr.right - cr.left);
        const int clientH = static_cast<int>(cr.bottom - cr.top);
        POINT tl{ 0, 0 };
        ClientToScreen(hwnd, &tl);
        grabWinW = winW;
        grabWinH = winH;
        grabOffX = std::clamp(static_cast<int>(tl.x - wr.left), 0, std::max(0, winW - 1));
        grabOffY = std::clamp(static_cast<int>(tl.y - wr.top), 0, std::max(0, winH - 1));
        // 客户区可能超出整窗位图边界，取交集后把宽高裁成偶数（H.264 要求）。
        frameW = std::min(clientW, winW - grabOffX) & ~1;
        frameH = std::min(clientH, winH - grabOffY) & ~1;
        if (winW < 16 || winH < 16 || frameW < 16 || frameH < 16)
        {
            log.Push("[错误] 目标窗口尺寸过小，无法录制。");
            return false;
        }
        targetWindow = hwnd;
        captureFps = std::max(1, cfg.fps);
        windowRestarts = 0;
    }

    // 音频直接写 WAV 临时文件，不进入 ffmpeg 输入，避免流探测阻塞与实时管道反压。
    if (hasAudio)
    {
        audio = std::make_unique<AudioEngine>(audioTempPath, log);
        if (!audio->Ok())
        {
            log.Push("[错误] 无法创建临时音频文件：" + audioTempPath);
            audio.reset();
            return false;
        }
    }

    if (windowMode)
    {
        windowCfg = cfg;
        if (!LaunchWindowFfmpeg())
        {
            audio.reset();
            return false;
        }
    }
    else
    {
        SECURITY_ATTRIBUTES sa = {};
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;

        HANDLE stdinRead = nullptr;
        HANDLE stderrWrite = nullptr;
        if (!CreatePipe(&stdinRead, &hStdinWrite, &sa, 0) ||
            !CreatePipe(&hStderrRead, &stderrWrite, &sa, 0))
        {
            log.Push("[错误] 创建管道失败。");
            if (stdinRead) CloseHandle(stdinRead);
            if (stderrWrite) CloseHandle(stderrWrite);
            if (hStdinWrite) { CloseHandle(hStdinWrite); hStdinWrite = nullptr; }
            if (hStderrRead) { CloseHandle(hStderrRead); hStderrRead = nullptr; }
            audio.reset();
            return false;
        }
        SetHandleInformation(hStdinWrite, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(hStderrRead, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOW si = {};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.hStdInput = stdinRead;
        si.hStdOutput = stderrWrite;
        si.hStdError = stderrWrite;
        si.wShowWindow = SW_HIDE;

        PROCESS_INFORMATION pi = {};
        // 命令构造输出 UTF-8；CreateProcessW 需要 UTF-16 命令行。
        const std::wstring cmdWide = Utf8ToWide(BuildVideoCommand(cfg, videoTempPath));
        std::vector<wchar_t> mutableCmd(cmdWide.begin(), cmdWide.end());
        mutableCmd.push_back(L'\0');

        BOOL created = CreateProcessW(ffmpegWide.c_str(), mutableCmd.data(), nullptr, nullptr,
            TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
        CloseHandle(stdinRead);
        CloseHandle(stderrWrite);

        if (!created)
        {
            log.Push("[错误] ffmpeg 启动失败，错误码：" + std::to_string(GetLastError()));
            CloseHandle(hStdinWrite); hStdinWrite = nullptr;
            CloseHandle(hStderrRead); hStderrRead = nullptr;
            audio.reset();
            return false;
        }

        hProcess = pi.hProcess;
        processId = pi.dwProcessId;
        CloseHandle(pi.hThread);
    }

    startTime = std::chrono::steady_clock::now();
    if (audio) audio->Start(cfg);
    if (windowMode)
    {
        captureRunning.store(true);
        captureThread = std::thread([this] { WindowCaptureThreadFunc(); });
    }
    stderrThread = std::thread([this] { StderrThreadFunc(); });
    running.store(true);

    log.Push("录制已开始，输出：" + cfg.outputPath);
    return true;
}

// 为“指定窗口”模式创建 stdin/stderr 管道并启动 ffmpeg（经 stdin 接收 BGRA 原始帧）。
// Start() 首次启动与抓帧线程的异常自动重启都走这里。
bool Recorder::LaunchWindowFfmpeg()
{
    const std::wstring ffmpegWide = Utf8ToWide(ffmpegPath);
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE stdinRead = nullptr;
    HANDLE stderrWrite = nullptr;
    // stdin 要承载 1080p 原始帧，给足管道缓冲，避免每帧被 4KB 缓冲切碎阻塞。
    const DWORD stdinPipeSize = 4u * 1024u * 1024u;
    if (!CreatePipe(&stdinRead, &hStdinWrite, &sa, stdinPipeSize) ||
        !CreatePipe(&hStderrRead, &stderrWrite, &sa, 0))
    {
        log.Push("[错误] 创建管道失败。");
        if (stdinRead) CloseHandle(stdinRead);
        if (stderrWrite) CloseHandle(stderrWrite);
        if (hStdinWrite) { CloseHandle(hStdinWrite); hStdinWrite = nullptr; }
        if (hStderrRead) { CloseHandle(hStderrRead); hStderrRead = nullptr; }
        return false;
    }
    SetHandleInformation(hStdinWrite, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(hStderrRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdInput = stdinRead;
    si.hStdOutput = stderrWrite;
    si.hStdError = stderrWrite;
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi = {};
    // 命令构造输出 UTF-8；CreateProcessW 需要 UTF-16 命令行。
    const std::wstring cmdWide = Utf8ToWide(
        BuildWindowVideoCommand(windowCfg, videoTempPath, frameW, frameH));
    std::vector<wchar_t> mutableCmd(cmdWide.begin(), cmdWide.end());
    mutableCmd.push_back(L'\0');

    const BOOL created = CreateProcessW(ffmpegWide.c_str(), mutableCmd.data(), nullptr, nullptr,
        TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    const DWORD lastError = created ? 0 : GetLastError();
    CloseHandle(stdinRead);
    CloseHandle(stderrWrite);

    if (!created)
    {
        log.Push("[错误] ffmpeg 启动失败，错误码：" + std::to_string(lastError));
        CloseHandle(hStdinWrite); hStdinWrite = nullptr;
        CloseHandle(hStderrRead); hStderrRead = nullptr;
        return false;
    }
    hProcess = pi.hProcess;
    processId = pi.dwProcessId;
    CloseHandle(pi.hThread);
    return true;
}

// 抓帧线程发现写帧失败（ffmpeg 进程已退出或管道已断）时调用：回收旧进程并重新启动，
// 新进程从当前帧继续编码（已录内容丢失，最多重试 2 次）。
bool Recorder::RestartWindowFfmpeg()
{
    constexpr int kMaxRestarts = 2;
    if (++windowRestarts > kMaxRestarts)
        return false;

    if (hProcess)
    {
        DWORD exitCode = STILL_ACTIVE;
        if (WaitForSingleObject(hProcess, 1500) == WAIT_TIMEOUT)
        {
            GetExitCodeProcess(hProcess, &exitCode);
            if (exitCode == STILL_ACTIVE)
            {
                TerminateProcess(hProcess, 1);
                WaitForSingleObject(hProcess, 1000);
            }
        }
        GetExitCodeProcess(hProcess, &exitCode);
        log.Push("[警告] ffmpeg 异常退出（退出码 " + std::to_string(exitCode) +
            "），正在自动重启并继续录制（第 " + std::to_string(windowRestarts) + " 次）。");
        CloseHandle(hProcess);
        hProcess = nullptr;
    }
    if (hStdinWrite) { CloseHandle(hStdinWrite); hStdinWrite = nullptr; }
    if (stderrThread.joinable()) stderrThread.join();
    if (hStderrRead) { CloseHandle(hStderrRead); hStderrRead = nullptr; }

    if (!LaunchWindowFfmpeg())
    {
        log.Push("[错误] 重新启动 ffmpeg 失败。");
        return false;
    }
    stderrThread = std::thread([this] { StderrThreadFunc(); });
    return true;
}

void Recorder::Stop()
{
    if (!running.exchange(false)) return;

    // 0) 窗口模式：先停抓帧线程，避免它继续往管道写帧。
    if (windowMode)
    {
        captureRunning.store(false);
        if (captureThread.joinable()) captureThread.join();
    }

    // 1) 停止音频采集并回填 WAV 头。
    if (audio) audio->Stop();

    // 2) 区域/全屏模式通过 stdin 发送 q 让 ffmpeg 正常收尾并写出 moov；
    //    窗口模式关闭 stdin 给出 EOF，结束 rawvideo 原始流。
    if (windowMode)
    {
        if (hStdinWrite) { CloseHandle(hStdinWrite); hStdinWrite = nullptr; }
    }
    else if (hStdinWrite)
    {
        const char quit[] = "q\n";
        DWORD written = 0;
        WriteFile(hStdinWrite, quit, 2, &written, nullptr);
    }

    bool ok = true;
    if (hProcess)
    {
        if (WaitForSingleObject(hProcess, 10000) == WAIT_TIMEOUT)
        {
            log.Push("[警告] ffmpeg 未在 10 秒内退出，强制终止。");
            TerminateProcess(hProcess, 1);
            WaitForSingleObject(hProcess, 3000);
        }
        DWORD exitCode = 0;
        GetExitCodeProcess(hProcess, &exitCode);
        ok = exitCode == 0;
        if (!ok) log.Push("[警告] ffmpeg 退出码：" + std::to_string(exitCode));
        CloseHandle(hProcess);
        hProcess = nullptr;
    }
    if (hStdinWrite) { CloseHandle(hStdinWrite); hStdinWrite = nullptr; }
    if (stderrThread.joinable()) stderrThread.join();
    if (hStderrRead) { CloseHandle(hStderrRead); hStderrRead = nullptr; }

    const std::wstring videoWide = Utf8ToWide(videoTempPath);
    const std::wstring audioWide = Utf8ToWide(audioTempPath);
    const std::wstring outWide = Utf8ToWide(outputPath);
    const bool videoExists = GetFileAttributesW(videoWide.c_str()) != INVALID_FILE_ATTRIBUTES;

    if (ok && videoExists)
    {
        if (hasAudio)
        {
            log.Push("[封装] 正在合并视频与音频...");
            if (RunMux(ffmpegPath, videoTempPath, audioTempPath, outputPath))
            {
                DeleteFileW(videoWide.c_str());
                DeleteFileW(audioWide.c_str());
                log.Push("录制已停止，文件已封装完成：" + outputPath);
            }
            else
            {
                log.Push("[错误] 音视频混流失败，已保留临时文件：" + videoTempPath +
                    " 与 " + audioTempPath);
            }
        }
        else
        {
            if (MoveFileExW(videoWide.c_str(), outWide.c_str(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED))
                log.Push("录制已停止，文件已封装完成：" + outputPath);
            else
                log.Push("[错误] 无法写入输出文件，错误码：" +
                    std::to_string(GetLastError()) + "，临时文件保留：" + videoTempPath);
        }
    }
    else if (!ok)
    {
        log.Push("[错误] 录制未正常结束，临时文件保留：" + videoTempPath +
            (hasAudio ? " 与 " + audioTempPath : ""));
    }
    else
    {
        log.Push("[错误] ffmpeg 未生成视频文件：" + videoTempPath);
    }

    audio.reset();
    processId = 0;
    windowMode = false;
    targetWindow = nullptr;
}

void Recorder::WindowCaptureThreadFunc()
{
    FrameGrabber grabber;
    if (!grabber.Init(grabWinW, grabWinH))
    {
        log.Push("[错误] 无法创建窗口抓帧缓冲。");
        captureRunning.store(false);
        return;
    }

    const size_t frameBytes = static_cast<size_t>(frameW) * static_cast<size_t>(frameH) * 4;
    const size_t rowBytes = static_cast<size_t>(frameW) * 4;
    std::vector<BYTE> frame(frameBytes, 0); // 当前发送帧（整窗位图裁剪出的客户区）
    std::vector<BYTE> last(frameBytes, 0);  // 上一有效帧：抓帧失败/窗口最小化时冻结画面
    bool hasLast = false;
    bool windowGoneLogged = false;
    bool ioOk = true;
    bool cancel = false;

    auto writeAll = [&](const BYTE* data, size_t size) -> bool
    {
        size_t sent = 0;
        while (sent < size)
        {
            if (!captureRunning.load()) { cancel = true; return false; }
            if (!hStdinWrite) return false;
            DWORD written = 0;
            if (!WriteFile(hStdinWrite, data + sent, static_cast<DWORD>(size - sent), &written, nullptr) ||
                written == 0)
                return false;
            sent += written;
        }
        return true;
    };

    // 写帧失败时：若只是 ffmpeg 进程异常退出，自动重启并从当前帧继续；否则视为致命错误。
    auto recoverOrFail = [&]() -> bool
    {
        if (cancel) return true; // 录制正在停止，不算错误
        if (RestartWindowFfmpeg()) return true;
        ioOk = false;
        return false;
    };

    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const double fps = static_cast<double>(captureFps > 0 ? captureFps : 30);
    auto dueTime = [&](long long index)
    {
        return start + std::chrono::duration_cast<Clock::duration>(
            std::chrono::duration<double>(static_cast<double>(index) / fps));
    };
    const auto halfInterval = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(0.5 / fps));

    long long index = 0;
    while (captureRunning.load())
    {
        const auto due = dueTime(index);
        const auto now = Clock::now();
        if (now < due)
        {
            const auto remainMs = std::chrono::duration_cast<std::chrono::milliseconds>(due - now).count();
            Sleep(static_cast<DWORD>(std::clamp<long long>(remainMs, 1, 4)));
            continue;
        }

        if (!IsWindow(targetWindow) && !windowGoneLogged)
        {
            log.Push("[警告] 目标窗口已关闭，画面将保持最后一帧，请手动停止录制。");
            windowGoneLogged = true;
        }

        if (grabber.Grab(targetWindow))
        {
            // 从整窗位图裁剪出客户区，宽高已按偶数约定截齐。
            for (int y = 0; y < frameH; ++y)
            {
                const BYTE* src = grabber.bits +
                    (static_cast<size_t>(y + grabOffY) * static_cast<size_t>(grabWinW) +
                        static_cast<size_t>(grabOffX)) * 4;
                std::memcpy(frame.data() + static_cast<size_t>(y) * rowBytes, src, rowBytes);
            }
            last = frame;
            hasLast = true;
        }
        else if (hasLast)
        {
            // 抓帧失败（如窗口被最小化或暂时无响应）：重复上一帧，保持时间轴连续。
            std::memcpy(frame.data(), last.data(), frameBytes);
        }
        // 尚未抓到任何有效帧时发送全黑占位帧。

        if (!writeAll(frame.data(), frameBytes))
        {
            if (!recoverOrFail()) break;
            if (cancel) break;
            continue; // 重启后重发当前帧，index 不推进，保持时间轴连续
        }
        ++index;

        // 抓帧+写管道耗时超过帧间隔时，用同一帧补齐时间轴，保证成片时长与真实时间一致。
        const auto after = Clock::now();
        while (captureRunning.load())
        {
            if (dueTime(index) + halfInterval > after) break;
            if (!writeAll(frame.data(), frameBytes))
            {
                if (!recoverOrFail() || cancel) break;
                continue;
            }
            ++index;
        }
        if (!ioOk) break;
    }

    grabber.Release();
    if (!ioOk && !cancel)
        log.Push("[错误] 向 ffmpeg 写入窗口帧失败，视频流中断。");
    captureRunning.store(false);
}

bool Recorder::RunMux(const std::string& ffmpegPathUtf8, const std::string& videoPath,
    const std::string& audioPath, const std::string& outPath)
{
    const std::wstring ffmpegWide = Utf8ToWide(ffmpegPathUtf8);
    const std::wstring cmdWide = Utf8ToWide(
        BuildMuxCommand(ffmpegPathUtf8, videoPath, audioPath, outPath));
    std::vector<wchar_t> mutableCmd(cmdWide.begin(), cmdWide.end());
    mutableCmd.push_back(L'\0');

    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE readEnd = nullptr;
    HANDLE writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &sa, 0))
    {
        log.Push("[错误] 混流管道创建失败，错误码：" + std::to_string(GetLastError()));
        return false;
    }
    SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);

    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
        OPEN_EXISTING, 0, nullptr);

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdInput = (nul != INVALID_HANDLE_VALUE) ? nul : nullptr;
    si.hStdOutput = writeEnd;
    si.hStdError = writeEnd;
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi = {};
    BOOL created = CreateProcessW(ffmpegWide.c_str(), mutableCmd.data(), nullptr, nullptr,
        TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(writeEnd);
    if (nul && nul != INVALID_HANDLE_VALUE) CloseHandle(nul);

    if (!created)
    {
        log.Push("[错误] 无法启动 ffmpeg 混流，错误码：" + std::to_string(GetLastError()));
        CloseHandle(readEnd);
        return false;
    }

    char buffer[2048];
    std::string partial;
    DWORD read = 0;
    while (ReadFile(readEnd, buffer, sizeof(buffer) - 1, &read, nullptr) && read > 0)
    {
        buffer[read] = '\0';
        partial += buffer;
        size_t pos;
        while ((pos = partial.find('\n')) != std::string::npos)
        {
            std::string line = partial.substr(0, pos);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) log.Push(line);
            partial.erase(0, pos + 1);
        }
    }
    if (!partial.empty()) log.Push(partial);
    CloseHandle(readEnd);

    if (WaitForSingleObject(pi.hProcess, 30000) == WAIT_TIMEOUT)
    {
        log.Push("[警告] 混流超时，已终止。");
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 3000);
    }
    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return exitCode == 0;
}

double Recorder::ElapsedSeconds() const
{
    if (!running.load()) return 0.0;
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
}

void Recorder::StderrThreadFunc()
{
    char buffer[2048];
    std::string partial;
    DWORD read = 0;
    while (hStderrRead && ReadFile(hStderrRead, buffer, sizeof(buffer) - 1, &read, nullptr) && read > 0)
    {
        buffer[read] = '\0';
        partial += buffer;
        size_t pos;
        while ((pos = partial.find('\n')) != std::string::npos)
        {
            std::string line = partial.substr(0, pos);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) log.Push(line);
            partial.erase(0, pos + 1);
        }
    }
    if (!partial.empty()) log.Push(partial);
}
