#include "Theme.h"

namespace {
// 强调色（蓝紫）与语义色（绿/红/橙）。
const ImVec4 kAccent      (0.35f, 0.58f, 0.98f, 1.0f);
const ImVec4 kSuccess     (0.20f, 0.72f, 0.45f, 1.0f);
const ImVec4 kSuccessHover(0.24f, 0.82f, 0.52f, 1.0f);
const ImVec4 kSuccessActive(0.16f, 0.62f, 0.38f, 1.0f);
const ImVec4 kDanger      (0.82f, 0.28f, 0.30f, 1.0f);
const ImVec4 kDangerHover (0.92f, 0.35f, 0.37f, 1.0f);
const ImVec4 kDangerActive(0.72f, 0.22f, 0.24f, 1.0f);
const ImVec4 kGhost       (0.20f, 0.24f, 0.31f, 1.0f);
const ImVec4 kGhostHover  (0.26f, 0.31f, 0.40f, 1.0f);
const ImVec4 kGhostActive (0.31f, 0.37f, 0.47f, 1.0f);
const ImVec4 kWarn        (1.00f, 0.68f, 0.28f, 1.0f);

bool ColoredButton(const char* label, const ImVec2& size,
    const ImVec4& normal, const ImVec4& hovered, const ImVec4& active)
{
    ImGui::PushStyleColor(ImGuiCol_Button, normal);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hovered);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, active);
    const bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    return clicked;
}
} // namespace

void Theme::Apply()
{
    ImGuiStyle& style = ImGui::GetStyle();

    // 圆角：窗口、面板、控件、滑块、滚动条、弹窗统一圆润化。
    style.WindowRounding      = 12.0f;
    style.ChildRounding       = 8.0f;
    style.FrameRounding       = 8.0f;
    style.GrabRounding        = 8.0f;
    style.ScrollbarRounding   = 8.0f;
    style.PopupRounding       = 8.0f;
    style.TabRounding         = 6.0f;
    style.WindowBorderSize    = 1.0f;
    style.FrameBorderSize     = 0.0f;

    // 间距：增加留白，控件更高更舒展。
    style.WindowPadding       = ImVec2(18.0f, 16.0f);
    style.FramePadding        = ImVec2(10.0f, 7.0f);
    style.ItemSpacing         = ImVec2(10.0f, 8.0f);
    style.ItemInnerSpacing    = ImVec2(8.0f, 6.0f);
    style.ScrollbarSize       = 12.0f;
    style.GrabMinSize         = 14.0f;

    ImVec4* c = style.Colors;
    c[ImGuiCol_Text]              = ImVec4(0.92f, 0.94f, 0.97f, 1.00f);
    c[ImGuiCol_TextDisabled]      = ImVec4(0.56f, 0.59f, 0.65f, 1.00f);
    c[ImGuiCol_WindowBg]          = ImVec4(0.10f, 0.12f, 0.15f, 1.00f);
    c[ImGuiCol_ChildBg]           = ImVec4(0.08f, 0.09f, 0.12f, 1.00f);
    c[ImGuiCol_PopupBg]           = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
    c[ImGuiCol_Border]            = ImVec4(0.27f, 0.30f, 0.37f, 1.00f);
    c[ImGuiCol_BorderShadow]      = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_FrameBg]           = ImVec4(0.16f, 0.18f, 0.23f, 1.00f);
    c[ImGuiCol_FrameBgHovered]    = ImVec4(0.22f, 0.25f, 0.31f, 1.00f);
    c[ImGuiCol_FrameBgActive]     = ImVec4(0.27f, 0.31f, 0.38f, 1.00f);
    c[ImGuiCol_TitleBg]           = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
    c[ImGuiCol_TitleBgActive]     = ImVec4(0.17f, 0.20f, 0.26f, 1.00f);
    c[ImGuiCol_TitleBgCollapsed]  = ImVec4(0.10f, 0.12f, 0.15f, 1.00f);
    c[ImGuiCol_MenuBarBg]         = ImVec4(0.13f, 0.15f, 0.19f, 1.00f);
    c[ImGuiCol_ScrollbarBg]       = ImVec4(0.08f, 0.09f, 0.12f, 1.00f);
    c[ImGuiCol_ScrollbarGrab]     = ImVec4(0.28f, 0.32f, 0.39f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.36f, 0.41f, 0.50f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.43f, 0.49f, 0.59f, 1.00f);
    c[ImGuiCol_CheckMark]         = kAccent;
    c[ImGuiCol_SliderGrab]        = kAccent;
    c[ImGuiCol_SliderGrabActive]  = ImVec4(0.50f, 0.70f, 1.00f, 1.00f);
    c[ImGuiCol_Button]            = kGhost;
    c[ImGuiCol_ButtonHovered]     = kGhostHover;
    c[ImGuiCol_ButtonActive]      = kGhostActive;
    c[ImGuiCol_Header]            = ImVec4(0.20f, 0.29f, 0.43f, 1.00f);
    c[ImGuiCol_HeaderHovered]     = ImVec4(0.26f, 0.37f, 0.54f, 1.00f);
    c[ImGuiCol_HeaderActive]      = ImVec4(0.31f, 0.44f, 0.63f, 1.00f);
    c[ImGuiCol_Separator]         = ImVec4(0.28f, 0.31f, 0.38f, 1.00f);
    c[ImGuiCol_SeparatorHovered]  = ImVec4(0.38f, 0.42f, 0.51f, 1.00f);
    c[ImGuiCol_SeparatorActive]   = kAccent;
    c[ImGuiCol_ResizeGrip]        = ImVec4(0.28f, 0.32f, 0.39f, 0.60f);
    c[ImGuiCol_ResizeGripHovered] = kAccent;
    c[ImGuiCol_ResizeGripActive]  = ImVec4(0.50f, 0.70f, 1.00f, 1.00f);
    c[ImGuiCol_Tab]               = ImVec4(0.17f, 0.20f, 0.25f, 1.00f);
    c[ImGuiCol_TabHovered]        = kGhostHover;
    c[ImGuiCol_TabSelected]       = ImVec4(0.26f, 0.38f, 0.55f, 1.00f);
    c[ImGuiCol_TabDimmed]         = ImVec4(0.13f, 0.15f, 0.19f, 1.00f);
    c[ImGuiCol_TabDimmedSelected] = ImVec4(0.21f, 0.29f, 0.41f, 1.00f);
    c[ImGuiCol_TextSelectedBg]    = ImVec4(0.22f, 0.40f, 0.68f, 0.45f);
    c[ImGuiCol_NavHighlight]      = kAccent;
    c[ImGuiCol_NavWindowingHighlight] = ImVec4(1.00f, 1.00f, 1.00f, 0.70f);
    c[ImGuiCol_NavWindowingDimBg] = ImVec4(0.80f, 0.80f, 0.80f, 0.20f);
    c[ImGuiCol_ModalWindowDimBg]  = ImVec4(0.80f, 0.80f, 0.80f, 0.35f);
}

void Theme::SectionHeader(const char* title)
{
    ImVec2 pos = ImGui::GetCursorScreenPos();
    const float h = ImGui::GetTextLineHeight();

    // 左侧圆角强调竖条。
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 accent = ImGui::ColorConvertFloat4ToU32(kAccent);
    dl->AddRectFilled(ImVec2(pos.x, pos.y + 1.0f), ImVec2(pos.x + 4.0f, pos.y + h - 1.0f), accent, 2.0f);

    ImGui::SetCursorScreenPos(ImVec2(pos.x + 12.0f, pos.y));
    ImGui::TextUnformatted(title);
    ImGui::Separator();
}

bool Theme::PrimaryButton(const char* label, const ImVec2& size)
{
    return ColoredButton(label, size, kSuccess, kSuccessHover, kSuccessActive);
}

bool Theme::DangerButton(const char* label, const ImVec2& size)
{
    return ColoredButton(label, size, kDanger, kDangerHover, kDangerActive);
}

bool Theme::GhostButton(const char* label, const ImVec2& size)
{
    return ColoredButton(label, size, kGhost, kGhostHover, kGhostActive);
}

void Theme::StatusText(bool ok, const char* text)
{
    ImVec2 pos = ImGui::GetCursorScreenPos();
    const float h = ImGui::GetTextLineHeight();
    const ImVec4 color = ok ? kSuccess : kWarn;
    const float radius = 4.0f;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddCircleFilled(ImVec2(pos.x + radius, pos.y + h * 0.5f), radius,
        ImGui::ColorConvertFloat4ToU32(color));

    ImGui::SetCursorScreenPos(ImVec2(pos.x + 14.0f, pos.y));
    ImGui::TextColored(color, "%s", text);
}
