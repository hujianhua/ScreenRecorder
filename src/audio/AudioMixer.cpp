#include "AudioMixer.h"

#include <algorithm>
#include <cmath>

AudioMixer::AudioMixer(HANDLE pipe, LogSink& log) : pipe(pipe), log(log) {}

void AudioMixer::Push(int index, const float* data, size_t frames, int channels, int sampleRate)
{
    if (index < 0 || index > 1 || frames == 0 || channels <= 0 || sampleRate <= 0 || !data)
        return;

    const size_t outFrames = static_cast<size_t>(
        std::llround(static_cast<double>(frames) * 48000.0 / sampleRate));
    if (outFrames == 0) return;

    std::vector<float> out(outFrames * 2);
    for (size_t i = 0; i < outFrames; ++i)
    {
        double pos = static_cast<double>(i) * sampleRate / 48000.0;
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
    const size_t maxFloats = 48000 * 2; // 1 秒立体声
    if (q.size() > maxFloats) q.erase(q.begin(), q.end() - maxFloats);
}

void AudioMixer::Run()
{
    constexpr size_t chunkFrames = 960; // 20 ms @ 48 kHz
    std::vector<float> left(chunkFrames * 2);
    std::vector<float> right(chunkFrames * 2);
    std::vector<short> pcm(chunkFrames * 2);

    while (!stop.load())
    {
        bool hasData = false;
        {
            std::lock_guard<std::mutex> lk(mtx);
            for (int i = 0; i < 2; ++i)
            {
                auto& dst = (i == 0) ? left : right;
                std::fill(dst.begin(), dst.end(), 0.0f);
                auto& q = queues[i];
                size_t n = std::min(dst.size(), q.size());
                for (size_t k = 0; k < n; ++k) dst[k] = q[k];
                q.erase(q.begin(), q.begin() + static_cast<std::ptrdiff_t>(n));
                if (n > 0) hasData = true;
            }
        }

        if (!hasData)
        {
            Sleep(10);
            continue;
        }

        for (size_t i = 0; i < pcm.size(); ++i)
        {
            float v = left[i] * 1.0f + right[i] * 0.9f;
            v = std::max(-1.0f, std::min(1.0f, v));
            pcm[i] = static_cast<short>(v * 32767.0f);
        }

        DWORD written = 0;
        if (!WriteFile(pipe, pcm.data(), static_cast<DWORD>(pcm.size() * sizeof(short)),
            &written, nullptr))
        {
            log.Push("[音频] 写入管道失败，停止混音。");
            break;
        }
    }
}

void AudioMixer::Stop()
{
    stop.store(true);
}
