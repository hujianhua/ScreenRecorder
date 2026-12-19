#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// 全屏半透明覆盖层，鼠标拖拽选择录制区域；返回虚拟屏幕坐标。
bool SelectScreenRegion(HWND parent, RECT& out);
