#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <imgui.h>

// HUD 仪表风格主题：深色底、青蓝信号色、细线框、等宽读数。
// 在 ImGui::CreateContext() 之后调用 Apply()；字体加载完成后调用 SetMonoFont()。
namespace Theme
{
    void Apply();
    void SetMonoFont(ImFont* font);
    ImFont* MonoFont();

    // 在主面板 Begin() 之后调用，绘制低对比度网格与四角定位标记。
    void DrawBackdrop();

    // 顶部状态条：左侧系统名，右侧运行状态。
    void TopStatus(const char* title, const char* state);

    // 细分隔线，左端带强调色短线。
    void Divider();

    // 带强调色方块的分节标题。
    void SectionHeader(const char* title);

    // 分级按钮：主操作（青蓝实心）、危险操作（红色描边）、次要操作（青蓝描边）。
    bool PrimaryButton(const char* label, const ImVec2& size = ImVec2(0, 0));
    bool DangerButton(const char* label, const ImVec2& size = ImVec2(0, 0));
    bool GhostButton(const char* label, const ImVec2& size = ImVec2(0, 0));

    // 彩色状态指示（菱形 + 文字）。
    void StatusText(bool ok, const char* text);
}
