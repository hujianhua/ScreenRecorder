#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>

#include "common/LogSink.h"

// 将系统声音与麦克风两路 PCM 重采样为 48 kHz 立体声并混合，按真实时钟写入 WAV 文件。
// 输出为 16-bit PCM / 48 kHz / 2 声道；样本数即时间轴，混流阶段再与视频合并。
class AudioMixer
{
public:
    AudioMixer(const std::string& wavPathUtf8, LogSink& log);
    ~AudioMixer();

    // WAV 临时文件是否成功创建。
    bool Ok() const { return file && file != INVALID_HANDLE_VALUE; }

    void Push(int index, const float* data, size_t frames, int channels, int sampleRate);
    void Run();
    void Stop();

private:
    void WriteSamples(const short* pcm, size_t frames);
    void FinalizeWav();

    std::mutex mtx;
    std::deque<float> queues[2];
    HANDLE file = nullptr;
    LogSink& log;
    std::atomic<bool> stop{ false };
    std::atomic<bool> failed{ false };
    uint64_t framesWritten = 0;
};
