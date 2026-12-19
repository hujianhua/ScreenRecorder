#pragma once

#include <string>
#include <vector>

struct AudioDeviceInfo
{
    std::wstring id;   // WASAPI 端点 ID；空字符串表示系统默认设备
    std::string name;  // UI 显示名
};

// render=true：枚举播放设备（用于系统声音环回）；false：枚举麦克风。
std::vector<AudioDeviceInfo> EnumAudioDevices(bool render);
