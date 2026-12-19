#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>
#include <vector>

#include "audio/AudioDevice.h"
#include "capture/MonitorEnumerator.h"
#include "capture/WindowEnumerator.h"

struct AppState;
class LogSink;
class Recorder;

// UI 依赖上下文：由 main 组装后传给各 UI 函数，避免全局变量。
struct UiContext
{
    LogSink* logSink = nullptr;
    Recorder* recorder = nullptr;
    AppState* state = nullptr;
    HWND hwnd = nullptr;
    std::vector<AudioDeviceInfo>* outputDevices = nullptr;
    std::vector<AudioDeviceInfo>* inputDevices = nullptr;
    std::vector<WindowInfo>* windows = nullptr;
    std::vector<MonitorInfo>* monitors = nullptr;
};

void UiRefreshDevices(UiContext& ctx);
void UiRefreshWindows(UiContext& ctx);
void UiRefreshMonitors(UiContext& ctx);
void UiDraw(UiContext& ctx);
