#include "Recorder.h"

#include <string>
#include <vector>

#include "audio/AudioMixer.h"
#include "audio/WasapiCapture.h"
#include "common/StringUtil.h"
#include "ffmpeg/CommandBuilder.h"

// ---------------- 音频引擎（系统环回 + 麦克风 → 混音管道） ----------------
class Recorder::AudioEngine
{
public:
    AudioEngine(LogSink& log, HANDLE pipe)
        : mixer(std::make_shared<AudioMixer>(pipe, log)), log(log) {}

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

    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE stdinRead = nullptr;
    HANDLE stderrWrite = nullptr;
    if (!CreatePipe(&stdinRead, &hStdinWrite, &sa, 0) ||
        !CreatePipe(&hStderrRead, &stderrWrite, &sa, 0))
    {
        log.Push("[错误] 创建管道失败。");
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
    // BuildFfmpegCommand 输出 UTF-8；CreateProcessW 需要 UTF-16 命令行。
    const std::wstring cmdWide = Utf8ToWide(BuildFfmpegCommand(cfg));
    std::vector<wchar_t> mutableCmd(cmdWide.begin(), cmdWide.end());
    mutableCmd.push_back(L'\0');

    BOOL created = CreateProcessW(ffmpegWide.c_str(), mutableCmd.data(), nullptr, nullptr,
        TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(stdinRead);
    CloseHandle(stderrWrite);

    if (!created)
    {
        log.Push("[错误] ffmpeg 启动失败，错误码：" + std::to_string(GetLastError()));
        CloseHandle(hStdinWrite);
        CloseHandle(hStderrRead);
        hStdinWrite = hStderrRead = nullptr;
        return false;
    }

    hProcess = pi.hProcess;
    processId = pi.dwProcessId;
    CloseHandle(pi.hThread);

    startTime = std::chrono::steady_clock::now();
    audio = std::make_unique<AudioEngine>(log, hStdinWrite);
    audio->Start(cfg);

    stderrThread = std::thread([this] { StderrThreadFunc(); });
    running.store(true);

    log.Push("录制已开始，输出：" + cfg.outputPath);
    return true;
}

void Recorder::Stop()
{
    if (!running.exchange(false)) return;

    if (audio) audio->Stop();
    if (hStdinWrite)
    {
        CloseHandle(hStdinWrite);
        hStdinWrite = nullptr;
    }

    if (hProcess)
    {
        if (WaitForSingleObject(hProcess, 10000) == WAIT_TIMEOUT)
            TerminateProcess(hProcess, 1);
        CloseHandle(hProcess);
        hProcess = nullptr;
    }

    if (stderrThread.joinable()) stderrThread.join();
    if (hStderrRead)
    {
        CloseHandle(hStderrRead);
        hStderrRead = nullptr;
    }
    audio.reset();
    processId = 0;
    log.Push("录制已停止，文件已封装完成。");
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
