#include "Recorder.h"

#include <string>
#include <vector>

#include "audio/AudioMixer.h"
#include "audio/WasapiCapture.h"
#include "common/StringUtil.h"
#include "ffmpeg/CommandBuilder.h"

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
    // BuildVideoCommand 输出 UTF-8；CreateProcessW 需要 UTF-16 命令行。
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

    startTime = std::chrono::steady_clock::now();
    if (audio) audio->Start(cfg);
    stderrThread = std::thread([this] { StderrThreadFunc(); });
    running.store(true);

    log.Push("录制已开始，输出：" + cfg.outputPath);
    return true;
}

void Recorder::Stop()
{
    if (!running.exchange(false)) return;

    // 1) 停止音频采集并回填 WAV 头。
    if (audio) audio->Stop();

    // 2) 通过 stdin 发送 q，让 ffmpeg 正常收尾并写出 moov。
    if (hStdinWrite)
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
