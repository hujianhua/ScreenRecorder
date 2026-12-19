#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

#include "RecorderConfig.h"
#include "common/LogSink.h"

// 编排层：启动 ffmpeg 进程、管理 WASAPI 音频采集与混音、控制录制生命周期。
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

    LogSink& log;
    std::atomic<bool> running{ false };
    std::chrono::steady_clock::time_point startTime;

    HANDLE hStdinWrite = nullptr;   // ffmpeg 命令输入（停止时发送 q）
    HANDLE hStderrRead = nullptr;
    HANDLE hAudioPipe = nullptr;    // Windows 命名管道，向 ffmpeg 提供 PCM 音频
    HANDLE hProcess = nullptr;
    DWORD processId = 0;

    std::unique_ptr<AudioEngine> audio;
    std::thread stderrThread;
};
