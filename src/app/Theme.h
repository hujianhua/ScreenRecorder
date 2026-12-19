#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <imgui.h>

// 全局视觉主题：圆角、深色配色与常用控件样式。
// 在 ImGui::CreateContext() 之后调用 Apply()，其余辅助函数供 UI 层复用。
namespace Theme
{
    void Apply();

    // 带强调色竖条的分节标题（替代纯文字 + 分隔线）。
    void SectionHeader(const char* title);

    // 分级按钮：主操作（绿）、危险操作（红）、次要操作（灰蓝）。
    bool PrimaryButton(const char* label, const ImVec2& size = ImVec2(0, 0));
    bool DangerButton(const char* label, const ImVec2& size = ImVec2(0, 0));
    bool GhostButton(const char* label, const ImVec2& size = ImVec2(0, 0));

    // 彩色状态指示（圆点 + 文字）。
    void StatusText(bool ok, const char* text);
}
