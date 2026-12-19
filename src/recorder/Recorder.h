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

// 编排层：视频采集与音频采集解耦，音频由 WASAPI 写入 WAV，停止后混流为 MP4。
// - 全屏 / 自定义区域：ffmpeg gdigrab 直接录桌面区域；
// - 指定窗口：本类用 PrintWindow(PW_RENDERFULLCONTENT) 按窗口句柄抓客户区帧，
//   经 stdin 以 BGRA rawvideo 送入 ffmpeg 编码，避免按标题匹配抓到同名/隐藏窗口。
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
    void WindowCaptureThreadFunc();
    bool LaunchWindowFfmpeg();
    bool RestartWindowFfmpeg();
    bool RunMux(const std::string& ffmpegPath, const std::string& videoPath,
        const std::string& audioPath, const std::string& outputPath);

    LogSink& log;
    std::atomic<bool> running{ false };
    std::chrono::steady_clock::time_point startTime;

    HANDLE hStdinWrite = nullptr;   // 区域/全屏：发送 q；窗口模式：写入原始帧
    HANDLE hStderrRead = nullptr;
    HANDLE hProcess = nullptr;
    DWORD processId = 0;

    std::string ffmpegPath;
    std::string outputPath;
    std::string videoTempPath;
    std::string audioTempPath;
    bool hasAudio = false;

    // 指定窗口模式抓帧参数
    bool windowMode = false;
    HWND targetWindow = nullptr;
    int grabWinW = 0;   // 整窗位图尺寸（PrintWindow 输出）
    int grabWinH = 0;
    int grabOffX = 0;   // 客户区在整窗位图中的左上偏移
    int grabOffY = 0;
    int frameW = 0;     // 送入编码器的客户区尺寸（已取偶数）
    int frameH = 0;
    int captureFps = 30;
    int windowRestarts = 0; // 窗口模式 ffmpeg 异常退出后的自动重启次数
    RecorderConfig windowCfg; // 窗口模式启动参数（ffmpeg 异常退出后据此重启）
    std::atomic<bool> captureRunning{ false };
    std::thread captureThread;

    std::unique_ptr<AudioEngine> audio;
    std::thread stderrThread;
};
