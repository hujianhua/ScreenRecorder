#include "AudioMixer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <vector>

#include <mmsystem.h>

#include "common/StringUtil.h"

namespace {
constexpr uint32_t kOutRate = 48000;
constexpr uint16_t kOutChannels = 2;
constexpr uint16_t kOutBits = 16;
constexpr size_t kChunkFrames = 480; // 10 ms @ 48 kHz

void Put16(unsigned char* p, uint16_t v)
{
    p[0] = static_cast<unsigned char>(v & 0xff);
    p[1] = static_cast<unsigned char>((v >> 8) & 0xff);
}

void Put32(unsigned char* p, uint32_t v)
{
    p[0] = static_cast<unsigned char>(v & 0xff);
    p[1] = static_cast<unsigned char>((v >> 8) & 0xff);
    p[2] = static_cast<unsigned char>((v >> 16) & 0xff);
    p[3] = static_cast<unsigned char>((v >> 24) & 0xff);
}
} // namespace

AudioMixer::AudioMixer(const std::string& wavPathUtf8, LogSink& log) : log(log)
{
    const std::wstring wide = Utf8ToWide(wavPathUtf8);
    file = CreateFileW(wide.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
        FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        file = nullptr;
        log.Push("[音频] 无法创建临时 WAV 文件：" + wavPathUtf8);
        return;
    }

    // 先写入 44 字节占位头，停止时回填 RIFF/data 长度。
    unsigned char header[44] = {};
    DWORD written = 0;
    WriteFile(file, header, sizeof(header), &written, nullptr);
}

AudioMixer::~AudioMixer()
{
    if (file)
    {
        CloseHandle(file);
        file = nullptr;
    }
}

void AudioMixer::Push(int index, const float* data, size_t frames, int channels, int sampleRate)
{
    if (index < 0 || index > 1 || frames == 0 || channels <= 0 || sampleRate <= 0 || !data)
        return;

    const size_t outFrames = static_cast<size_t>(
        std::llround(static_cast<double>(frames) * kOutRate / sampleRate));
    if (outFrames == 0) return;

    std::vector<float> out(outFrames * 2);
    for (size_t i = 0; i < outFrames; ++i)
    {
        double pos = static_cast<double>(i) * sampleRate / kOutRate;
        size_t i0 = static_cast<size_t>(pos);
        if (i0 >= frames) i0 = frames - 1;
        size_t i1 = std::min(i0 + 1, frames - 1);
        float f = static_cast<float>(pos - i0);
        float l0 = data[i0 * channels];
        float l1 = data[i1 * channels];
        float r0 = channels > 1 ? data[i0 * channels + 1] : l0;
        float r1 = channels > 1 ? data[i1 * channels + 1] : l1;
        out[i * 2] = l0 + (l1 - l0) * f;
        out[i * 2 + 1] = r0 + (r1 - r0) * f;
    }

    std::lock_guard<std::mutex> lk(mtx);
    auto& q = queues[index];
    q.insert(q.end(), out.begin(), out.end());
    const size_t maxFloats = static_cast<size_t>(kOutRate) * 2 * 2; // 2 秒立体声缓冲
    if (q.size() > maxFloats) q.erase(q.begin(), q.end() - maxFloats);
}

void AudioMixer::Run()
{
    if (!file) return;

    // 1 ms 定时器分辨率，配合真实时钟目标采样数，避免 Sleep 误差累积成时钟漂移。
    timeBeginPeriod(1);

    std::vector<float> left(kChunkFrames * 2);
    std::vector<float> right(kChunkFrames * 2);
    std::vector<short> pcm(kChunkFrames * 2);
    const auto t0 = std::chrono::steady_clock::now();

    for (;;)
    {
        const bool stopping = stop.load();
        const double elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - t0).count();
        uint64_t target = static_cast<uint64_t>(elapsed * kOutRate);
        // 异常停顿后最多补 2 秒静音，避免一次写入过大。
        if (target > framesWritten + static_cast<uint64_t>(kOutRate) * 2)
            target = framesWritten + static_cast<uint64_t>(kOutRate) * 2;

        while (framesWritten < target && !failed.load())
        {
            const size_t want = static_cast<size_t>(
                std::min<uint64_t>(kChunkFrames, target - framesWritten));
            {
                std::lock_guard<std::mutex> lk(mtx);
                for (int i = 0; i < 2; ++i)
                {
                    auto& dst = (i == 0) ? left : right;
                    dst.assign(want * 2, 0.0f);
                    auto& q = queues[i];
                    const size_t n = std::min(dst.size(), q.size());
                    for (size_t k = 0; k < n; ++k) dst[k] = q[k];
                    q.erase(q.begin(), q.begin() + static_cast<std::ptrdiff_t>(n));
                }
            }

            for (size_t i = 0; i < want * 2; ++i)
            {
                float v = left[i] + right[i] * 0.9f;
                v = std::max(-1.0f, std::min(1.0f, v));
                pcm[i] = static_cast<short>(v * 32767.0f);
            }

            WriteSamples(pcm.data(), want);
            framesWritten += want;
        }

        if (stopping || failed.load()) break;
        Sleep(5);
    }

    FinalizeWav();
    timeEndPeriod(1);
}

void AudioMixer::Stop()
{
    stop.store(true);
}

void AudioMixer::WriteSamples(const short* pcm, size_t frames)
{
    const DWORD bytes = static_cast<DWORD>(frames * kOutChannels * sizeof(short));
    DWORD written = 0;
    if (!WriteFile(file, pcm, bytes, &written, nullptr) || written != bytes)
    {
        log.Push("[音频] 写入 WAV 失败，错误码：" + std::to_string(GetLastError()));
        failed.store(true);
    }
}

void AudioMixer::FinalizeWav()
{
    const uint32_t dataBytes = static_cast<uint32_t>(
        framesWritten * kOutChannels * (kOutBits / 8));

    unsigned char h[44] = {};
    std::memcpy(h, "RIFF", 4);
    Put32(h + 4, 36 + dataBytes);
    std::memcpy(h + 8, "WAVE", 4);
    std::memcpy(h + 12, "fmt ", 4);
    Put32(h + 16, 16);
    Put16(h + 20, 1);                                        // PCM
    Put16(h + 22, kOutChannels);
    Put32(h + 24, kOutRate);
    Put32(h + 28, kOutRate * kOutChannels * (kOutBits / 8)); // byte rate
    Put16(h + 32, kOutChannels * (kOutBits / 8));            // block align
    Put16(h + 34, kOutBits);
    std::memcpy(h + 36, "data", 4);
    Put32(h + 40, dataBytes);

    SetFilePointer(file, 0, nullptr, FILE_BEGIN);
    DWORD written = 0;
    WriteFile(file, h, sizeof(h), &written, nullptr);
    FlushFileBuffers(file);
    // 立即关闭句柄，下一步 ffmpeg 混流需要读取该 WAV。
    CloseHandle(file);
    file = nullptr;
}
