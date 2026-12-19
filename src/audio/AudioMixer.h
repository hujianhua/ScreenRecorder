#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cstddef>
#include <deque>
#include <mutex>
#include <vector>

#include "common/LogSink.h"

// 将系统声音与麦克风两路 PCM 重采样为 48 kHz 立体声并混合，写入 ffmpeg 的 stdin 管道。
class AudioMixer
{
public:
    AudioMixer(HANDLE pipe, LogSink& log);

    void Push(int index, const float* data, size_t frames, int channels, int sampleRate);
    void Run();
    void Stop();

private:
    std::mutex mtx;
    std::deque<float> queues[2];
    HANDLE pipe;
    LogSink& log;
    std::atomic<bool> stop{ false };
};
