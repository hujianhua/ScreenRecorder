#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>
#include <vector>

// UI 层的可编辑状态；与 RecorderConfig 解耦，点击“开始录制”时再转换。
struct AppState
{
    int  mode = 0; // 0=全屏 1=区域 2=窗口
    int  monitorIndex = -1; // 全屏模式下：-1=所有显示器合并，>=0=指定显示器
    int  regionX = 0;
    int  regionY = 0;
    int  regionW = 1920;
    int  regionH = 1080;
    int  windowIndex = 0;
    int  fps = 30;
    bool drawMouse = true;
    int  crf = 23;
    bool systemAudio = true;
    int  outputDevice = 0;
    bool microphone = false;
    int  inputDevice = 0;
    char ffmpegPath[MAX_PATH] = {};
    char outputPath[MAX_PATH] = {};
    bool autoScroll = true;
    bool showLogPanel = true;
    bool showAboutPanel = false;
    std::vector<std::string> logs;

    AppState();
};
