#pragma once

#include <string>

struct RecorderConfig
{
    enum class Mode { Fullscreen = 0, Region = 1, Window = 2 };

    Mode mode = Mode::Fullscreen;
    int regionX = 0;
    int regionY = 0;
    int regionW = 1920;
    int regionH = 1080;
    std::string windowTitle;

    int fps = 30;
    bool drawMouse = true;
    int crf = 23;

    bool systemAudio = true;
    std::wstring systemDeviceId; // 空表示默认输出设备
    bool microphone = false;
    std::wstring micDeviceId;    // 空表示默认输入设备

    std::string ffmpegPath;
    std::string outputPath;
    // ffmpeg 的音频输入目标；由 Recorder 填入 Windows 命名管道，空值时回退 pipe:0。
    std::string audioInput;
};
