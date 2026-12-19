#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>
#include <vector>

// 单个物理/虚拟显示器的捕获范围（虚拟屏幕坐标，可能为负值）。
struct MonitorInfo
{
    std::string name;   // 形如 "显示器 1"（主显示器会追加标记）
    RECT rect{};        // 在虚拟桌面中的坐标
    bool primary = false;
};

// 按系统顺序枚举当前所有显示器。
std::vector<MonitorInfo> EnumMonitors();
