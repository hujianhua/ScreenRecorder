#include "WasapiCapture.h"

#include <algorithm>
#include <cstdio>
#include <vector>

#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ksmedia.h>

namespace {
// IEEE_FLOAT 子格式 GUID：{00000003-0000-0010-8000-00AA00389B71}
// 本地定义，避免依赖部分 Windows SDK 不提供的 ksguid.lib。
const GUID kIeeeFloatSubFormat = {
    0x00000003, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 }
};
} // namespace

WasapiCapture::WasapiCapture(int index, std::wstring deviceId, bool loopback, float gain,
    std::shared_ptr<AudioMixer> mixer, LogSink& log)
    : index(index), deviceId(std::move(deviceId)), loopback(loopback), gain(gain),
      mixer(std::move(mixer)), log(log) {}

WasapiCapture::~WasapiCapture()
{
    Stop();
}

void WasapiCapture::Start()
{
    thread = std::thread([this] { Run(); });
}

void WasapiCapture::Stop()
{
    stop.store(true);
    if (thread.joinable()) thread.join();
}

void WasapiCapture::Run()
{
    HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioCaptureClient* capture = nullptr;
    WAVEFORMATEX* mixFormat = nullptr;
    WAVEFORMATEX* closest = nullptr;
    HANDLE event = nullptr;

    do
    {
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
            IID_PPV_ARGS(&enumerator)))) break;

        if (deviceId.empty())
        {
            if (FAILED(enumerator->GetDefaultAudioEndpoint(loopback ? eRender : eCapture,
                eConsole, &device))) break;
        }
        else
        {
            if (FAILED(enumerator->GetDevice(deviceId.c_str(), &device))) break;
        }

        if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
            reinterpret_cast<void**>(&client)))) break;
        if (FAILED(client->GetMixFormat(&mixFormat))) break;

        WAVEFORMATEXTENSIBLE desired = {};
        desired.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        desired.Format.nChannels = 2;
        desired.Format.nSamplesPerSec = 48000;
        desired.Format.wBitsPerSample = 32;
        desired.Format.nBlockAlign = 8;
        desired.Format.nAvgBytesPerSec = 480000;
        desired.Format.cbSize = 22;
        desired.Samples.wValidBitsPerSample = 32;
        desired.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
        desired.SubFormat = kIeeeFloatSubFormat;

        WAVEFORMATEX* useFormat = mixFormat;
        if (SUCCEEDED(client->IsFormatSupported(AUDCLNT_SHAREMODE_SHARED,
            &desired.Format, &closest)))
        {
            useFormat = &desired.Format;
        }
        else if (closest)
        {
            useFormat = closest;
        }

        DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK |
            (loopback ? AUDCLNT_STREAMFLAGS_LOOPBACK : 0);
        if (FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags,
            10000000, 0, useFormat, nullptr)))
        {
            log.Push(loopback ? "[系统声音] 初始化失败。" : "[麦克风] 初始化失败。");
            break;
        }

        event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!event || FAILED(client->SetEventHandle(event))) break;

        if (FAILED(client->GetService(__uuidof(IAudioCaptureClient),
            reinterpret_cast<void**>(&capture)))) break;

        const int channels = useFormat->nChannels;
        const int sampleRate = static_cast<int>(useFormat->nSamplesPerSec);
        bool isFloat = false;
        if (useFormat->wFormatTag == WAVE_FORMAT_EXTENSIBLE)
        {
            auto* ext = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(useFormat);
            isFloat = IsEqualGUID(ext->SubFormat, kIeeeFloatSubFormat);
        }
        else
        {
            isFloat = (useFormat->wFormatTag == WAVE_FORMAT_IEEE_FLOAT);
        }
        const int bits = useFormat->wBitsPerSample;

        char fmtMsg[160];
        std::snprintf(fmtMsg, sizeof(fmtMsg),
            loopback ? "[系统声音] 已连接，格式：%d Hz / %d 声道。"
                     : "[麦克风] 已连接，格式：%d Hz / %d 声道。",
            sampleRate, channels);
        log.Push(fmtMsg);

        client->Start();
        while (!stop.load())
        {
            WaitForSingleObject(event, 200);
            if (stop.load()) break;

            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD bufferFlags = 0;
            if (FAILED(capture->GetBuffer(&data, &frames, &bufferFlags, nullptr, nullptr)))
                continue;
            if (frames == 0)
            {
                capture->ReleaseBuffer(0);
                continue;
            }

            std::vector<float> samples(static_cast<size_t>(frames) * channels, 0.0f);
            if (!(bufferFlags & AUDCLNT_BUFFERFLAGS_SILENT) && data)
            {
                if (isFloat && bits == 32)
                {
                    const float* src = reinterpret_cast<const float*>(data);
                    for (size_t i = 0; i < samples.size(); ++i)
                        samples[i] = src[i] * gain;
                }
                else if (bits == 16)
                {
                    const short* src = reinterpret_cast<const short*>(data);
                    for (size_t i = 0; i < samples.size(); ++i)
                        samples[i] = static_cast<float>(src[i]) / 32768.0f * gain;
                }
            }
            mixer->Push(index, samples.data(), frames, channels, sampleRate);
            capture->ReleaseBuffer(frames);
        }
        client->Stop();
    } while (false);

    if (capture) capture->Release();
    if (event) CloseHandle(event);
    if (mixFormat) CoTaskMemFree(mixFormat);
    if (closest && closest != mixFormat) CoTaskMemFree(closest);
    if (client) client->Release();
    if (device) device->Release();
    if (enumerator) enumerator->Release();
    if (co == S_OK) CoUninitialize();
}
