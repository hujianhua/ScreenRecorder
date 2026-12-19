#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>

#include "RecorderConfig.h"
#include "common/LogSink.h"

// 编排层：视频由 ffmpeg 单独录制，音频由 WASAPI 采集写入 WAV，停止后混流为 MP4。
class Recorder
{
public:
    explicit Recorder(LogSink& log);
    ~Recorder();

    bool Start(const RecorderConfig& cfg);
    void Stop();
    bool IsRunning() const { return running.load(); }
    double ElapsedSeconds() const;

private:
    class AudioEngine;

    void StderrThreadFunc();
    bool RunMux(const std::string& ffmpegPath, const std::string& videoPath,
        const std::string& audioPath, const std::string& outputPath);

    LogSink& log;
    std::atomic<bool> running{ false };
    std::chrono::steady_clock::time_point startTime;

    HANDLE hStdinWrite = nullptr;   // ffmpeg 命令输入（停止时发送 q）
    HANDLE hStderrRead = nullptr;
    HANDLE hProcess = nullptr;
    DWORD processId = 0;

    std::string ffmpegPath;
    std::string outputPath;
    std::string videoTempPath;
    std::string audioTempPath;
    bool hasAudio = false;

    std::unique_ptr<AudioEngine> audio;
    std::thread stderrThread;
};
