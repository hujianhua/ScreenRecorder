#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>
#include <vector>

// 可供“指定窗口”模式抓取的顶层窗口信息。
struct WindowInfo
{
    HWND hwnd = nullptr;
    std::string title; // UTF-8
    int width = 0;     // 客户区宽度（像素）
    int height = 0;    // 客户区高度（像素）
};

// 枚举可抓取的顶层窗口：可见、未最小化、未被 DWM cloaked、非工具窗口、客户区足够大，
// 并排除本进程自身窗口。按窗口句柄抓取，不再依赖 ffmpeg gdigrab 的标题匹配。
std::vector<WindowInfo> EnumCapturableWindows();
