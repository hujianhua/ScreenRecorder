#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>

struct RecorderConfig
{
    enum class Mode { Fullscreen = 0, Region = 1, Window = 2 };

    Mode mode = Mode::Fullscreen;
    int regionX = 0;
    int regionY = 0;
    int regionW = 1920;
    int regionH = 1080;
    HWND window = nullptr; // 指定窗口模式：目标窗口句柄（按句柄抓客户区，不依赖标题）

    int fps = 30;
    bool drawMouse = true;
    int crf = 23;

    bool systemAudio = true;
    std::wstring systemDeviceId; // 空表示默认输出设备
    bool microphone = false;
    std::wstring micDeviceId;    // 空表示默认输入设备

    std::string ffmpegPath;
    std::string outputPath;
};
