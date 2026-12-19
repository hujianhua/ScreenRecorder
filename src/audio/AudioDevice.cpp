#include "AudioDevice.h"

#include <windows.h>

#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>

#include "common/StringUtil.h"

std::vector<AudioDeviceInfo> EnumAudioDevices(bool render)
{
    std::vector<AudioDeviceInfo> result;
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool needUninit = (hr == S_OK);

    IMMDeviceEnumerator* enumerator = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        IID_PPV_ARGS(&enumerator))))
    {
        result.push_back({ L"", render ? "默认输出设备" : "默认输入设备" });

        IMMDeviceCollection* collection = nullptr;
        if (SUCCEEDED(enumerator->EnumAudioEndpoints(render ? eRender : eCapture,
            DEVICE_STATE_ACTIVE, &collection)))
        {
            UINT count = 0;
            collection->GetCount(&count);
            for (UINT i = 0; i < count; ++i)
            {
                IMMDevice* device = nullptr;
                if (FAILED(collection->Item(i, &device)) || !device) continue;

                std::wstring id;
                LPWSTR rawId = nullptr;
                if (SUCCEEDED(device->GetId(&rawId)) && rawId)
                {
                    id = rawId;
                    CoTaskMemFree(rawId);
                }

                std::string name = "未命名设备";
                IPropertyStore* props = nullptr;
                if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &props)) && props)
                {
                    PROPVARIANT value;
                    PropVariantInit(&value);
                    if (SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName, &value)) &&
                        value.vt == VT_LPWSTR && value.pwszVal)
                    {
                        name = WideToUtf8(value.pwszVal);
                    }
                    PropVariantClear(&value);
                    props->Release();
                }

                result.push_back({ id, name });
                device->Release();
            }
            collection->Release();
        }
        enumerator->Release();
    }

    if (needUninit) CoUninitialize();
    return result;
}
