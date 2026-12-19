#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <memory>
#include <string>
#include <thread>

#include "AudioMixer.h"
#include "common/LogSink.h"

// 单路 WASAPI 采集线程：loopback=true 捕获输出设备播放内容，false 捕获麦克风。
class WasapiCapture
{
public:
    WasapiCapture(int index, std::wstring deviceId, bool loopback, float gain,
        std::shared_ptr<AudioMixer> mixer, LogSink& log);
    ~WasapiCapture();

    void Start();
    void Stop();

private:
    void Run();

    int index;
    std::wstring deviceId;
    bool loopback;
    float gain;
    std::shared_ptr<AudioMixer> mixer;
    LogSink& log;
    std::atomic<bool> stop{ false };
    std::thread thread;
};
