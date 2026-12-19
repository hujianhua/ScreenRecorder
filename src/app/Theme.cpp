#include "Theme.h"

namespace {
// HUD 信号色体系：青蓝主色 + 绿/红/橙语义色。
const ImVec4 kAccent       (0.20f, 0.86f, 0.94f, 1.0f);
const ImVec4 kAccentDim    (0.10f, 0.42f, 0.50f, 1.0f);
const ImVec4 kSuccess      (0.36f, 0.92f, 0.66f, 1.0f);
const ImVec4 kDanger       (1.00f, 0.42f, 0.44f, 1.0f);
const ImVec4 kWarn         (1.00f, 0.74f, 0.34f, 1.0f);
const ImVec4 kInk          (0.02f, 0.05f, 0.07f, 1.0f);
const ImVec4 kText         (0.86f, 0.95f, 0.97f, 1.0f);
const ImVec4 kTextMuted    (0.48f, 0.63f, 0.67f, 1.0f);
const ImVec4 kPanel        (0.045f, 0.085f, 0.105f, 1.0f);
const ImVec4 kPanelRaised  (0.065f, 0.115f, 0.140f, 1.0f);
const ImVec4 kGrid         (0.18f, 0.48f, 0.54f, 0.10f);
const ImVec4 kBorder       (0.12f, 0.30f, 0.34f, 1.0f);

ImFont* gMonoFont = nullptr;

ImU32 Col(const ImVec4& c, float alphaScale = 1.0f)
{
    const float a = c.w * ImGui::GetStyle().Alpha * alphaScale;
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, a));
}

ImVec4 Mix(const ImVec4& a, const ImVec4& b, float t)
{
    return ImVec4(a.x + (b.x - a.x) * t,
                  a.y + (b.y - a.y) * t,
                  a.z + (b.z - a.z) * t,
                  a.w + (b.w - a.w) * t);
}

bool HudButton(const char* label, const ImVec2& size, const ImVec4& accent, bool filled)
{
    ImGuiStyle& style = ImGui::GetStyle();
    const ImVec2 textSize = ImGui::CalcTextSize(label);
    const float defaultW = textSize.x + style.FramePadding.x * 2.0f + 18.0f;
    const float defaultH = textSize.y + style.FramePadding.y * 2.0f;
    const ImVec2 buttonSize(size.x > 0.0f ? size.x : defaultW,
                            size.y > 0.0f ? size.y : defaultH);

    ImGui::InvisibleButton(label, buttonSize);
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    const bool pressed = ImGui::IsItemClicked();

    const ImVec2 a = ImGui::GetItemRectMin();
    const ImVec2 b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImVec4 bg = filled ? accent : kPanel;
    if (held)         bg = filled ? Mix(accent, kInk, 0.30f) : Mix(kPanel, accent, 0.30f);
    else if (hovered) bg = filled ? Mix(accent, kText, 0.16f) : Mix(kPanel, accent, 0.18f);

    dl->AddRectFilled(a, b, Col(bg), 3.0f);
    dl->AddRect(a, b, Col(accent, hovered || held ? 1.0f : 0.78f), 3.0f, 0, 1.0f);

    // 四角定位标记，替代传统按钮的阴影和渐变。
    const float k = 9.0f;
    const ImU32 corner = Col(accent);
    dl->AddLine(a, ImVec2(a.x + k, a.y), corner, 2.0f);
    dl->AddLine(a, ImVec2(a.x, a.y + k), corner, 2.0f);
    dl->AddLine(ImVec2(b.x, a.y), ImVec2(b.x - k, a.y), corner, 2.0f);
    dl->AddLine(ImVec2(b.x, a.y), ImVec2(b.x, a.y + k), corner, 2.0f);
    dl->AddLine(ImVec2(a.x, b.y), ImVec2(a.x + k, b.y), corner, 2.0f);
    dl->AddLine(ImVec2(a.x, b.y), ImVec2(a.x, b.y - k), corner, 2.0f);
    dl->AddLine(b, ImVec2(b.x - k, b.y), corner, 2.0f);
    dl->AddLine(b, ImVec2(b.x, b.y - k), corner, 2.0f);

    const ImVec2 textPos(
        a.x + (b.x - a.x - textSize.x) * 0.5f,
        a.y + (b.y - a.y - textSize.y) * 0.5f);
    dl->AddText(textPos, Col(filled ? kInk : kText), label);
    return pressed;
}
} // namespace

void Theme::Apply()
{
    ImGuiStyle& style = ImGui::GetStyle();

    // 硬朗轮廓：小圆角、细边框、紧凑间距。
    style.WindowRounding      = 4.0f;
    style.ChildRounding       = 3.0f;
    style.FrameRounding       = 3.0f;
    style.GrabRounding        = 1.0f;
    style.ScrollbarRounding   = 2.0f;
    style.PopupRounding       = 4.0f;
    style.TabRounding         = 2.0f;
    style.WindowBorderSize    = 1.0f;
    style.FrameBorderSize     = 1.0f;

    style.WindowPadding       = ImVec2(18.0f, 14.0f);
    style.FramePadding        = ImVec2(9.0f, 6.0f);
    style.ItemSpacing         = ImVec2(10.0f, 7.0f);
    style.ItemInnerSpacing    = ImVec2(8.0f, 5.0f);
    style.ScrollbarSize       = 10.0f;
    style.GrabMinSize         = 12.0f;

    ImVec4* c = style.Colors;
    c[ImGuiCol_Text]                 = kText;
    c[ImGuiCol_TextDisabled]         = kTextMuted;
    c[ImGuiCol_WindowBg]             = ImVec4(0.025f, 0.045f, 0.060f, 1.0f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.035f, 0.065f, 0.082f, 1.0f);
    c[ImGuiCol_PopupBg]              = ImVec4(0.040f, 0.075f, 0.095f, 1.0f);
    c[ImGuiCol_Border]               = kBorder;
    c[ImGuiCol_BorderShadow]         = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c[ImGuiCol_FrameBg]              = kPanel;
    c[ImGuiCol_FrameBgHovered]       = kPanelRaised;
    c[ImGuiCol_FrameBgActive]        = Mix(kPanelRaised, kAccent, 0.18f);
    c[ImGuiCol_TitleBg]              = kPanel;
    c[ImGuiCol_TitleBgActive]        = kPanelRaised;
    c[ImGuiCol_TitleBgCollapsed]     = kPanel;
    c[ImGuiCol_MenuBarBg]            = kPanel;
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.025f, 0.045f, 0.060f, 1.0f);
    c[ImGuiCol_ScrollbarGrab]        = kAccentDim;
    c[ImGuiCol_ScrollbarGrabHovered] = Mix(kAccentDim, kAccent, 0.45f);
    c[ImGuiCol_ScrollbarGrabActive]  = kAccent;
    c[ImGuiCol_CheckMark]            = kAccent;
    c[ImGuiCol_SliderGrab]           = kAccentDim;
    c[ImGuiCol_SliderGrabActive]     = kAccent;
    c[ImGuiCol_Button]               = kPanel;
    c[ImGuiCol_ButtonHovered]        = kPanelRaised;
    c[ImGuiCol_ButtonActive]         = Mix(kPanelRaised, kAccent, 0.20f);
    c[ImGuiCol_Header]               = ImVec4(0.06f, 0.17f, 0.20f, 1.0f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.08f, 0.24f, 0.28f, 1.0f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.10f, 0.32f, 0.36f, 1.0f);
    c[ImGuiCol_Separator]            = kBorder;
    c[ImGuiCol_SeparatorHovered]     = kAccentDim;
    c[ImGuiCol_SeparatorActive]      = kAccent;
    c[ImGuiCol_ResizeGrip]           = kAccentDim;
    c[ImGuiCol_ResizeGripHovered]    = kAccent;
    c[ImGuiCol_ResizeGripActive]     = kAccent;
    c[ImGuiCol_Tab]                  = kPanel;
    c[ImGuiCol_TabHovered]           = kPanelRaised;
    c[ImGuiCol_TabSelected]          = ImVec4(0.08f, 0.24f, 0.28f, 1.0f);
    c[ImGuiCol_TabDimmed]            = ImVec4(0.035f, 0.065f, 0.082f, 1.0f);
    c[ImGuiCol_TabDimmedSelected]    = ImVec4(0.06f, 0.17f, 0.20f, 1.0f);
    c[ImGuiCol_TextSelectedBg]       = ImVec4(0.12f, 0.42f, 0.48f, 0.45f);
    c[ImGuiCol_NavHighlight]         = kAccent;
    c[ImGuiCol_NavWindowingHighlight] = ImVec4(0.86f, 0.95f, 0.97f, 0.70f);
    c[ImGuiCol_NavWindowingDimBg]    = ImVec4(0.02f, 0.05f, 0.07f, 0.60f);
    c[ImGuiCol_ModalWindowDimBg]     = ImVec4(0.02f, 0.05f, 0.07f, 0.72f);
}

void Theme::SetMonoFont(ImFont* font)
{
    gMonoFont = font;
}

ImFont* Theme::MonoFont()
{
    return gMonoFont ? gMonoFont : ImGui::GetFont();
}

void Theme::DrawBackdrop()
{
    const ImVec2 p = ImGui::GetWindowPos();
    const ImVec2 s = ImGui::GetWindowSize();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    const float step = 32.0f;
    const ImU32 grid = Col(kGrid);
    for (float x = p.x; x <= p.x + s.x; x += step)
        dl->AddLine(ImVec2(x, p.y), ImVec2(x, p.y + s.y), grid, 1.0f);
    for (float y = p.y; y <= p.y + s.y; y += step)
        dl->AddLine(ImVec2(p.x, y), ImVec2(p.x + s.x, y), grid, 1.0f);

    const float inset = 7.0f;
    const float k = 18.0f;
    const ImU32 mark = Col(kAccent, 0.55f);
    const ImVec2 a(p.x + inset, p.y + inset);
    const ImVec2 b(p.x + s.x - inset, p.y + s.y - inset);
    dl->AddLine(a, ImVec2(a.x + k, a.y), mark, 1.5f);
    dl->AddLine(a, ImVec2(a.x, a.y + k), mark, 1.5f);
    dl->AddLine(ImVec2(b.x, a.y), ImVec2(b.x - k, a.y), mark, 1.5f);
    dl->AddLine(ImVec2(b.x, a.y), ImVec2(b.x, a.y + k), mark, 1.5f);
    dl->AddLine(ImVec2(a.x, b.y), ImVec2(a.x + k, b.y), mark, 1.5f);
    dl->AddLine(ImVec2(a.x, b.y), ImVec2(a.x, b.y - k), mark, 1.5f);
    dl->AddLine(b, ImVec2(b.x - k, b.y), mark, 1.5f);
    dl->AddLine(b, ImVec2(b.x, b.y - k), mark, 1.5f);
}

void Theme::TopStatus(const char* title, const char* state)
{
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float avail = ImGui::GetContentRegionAvail().x;
    const float h = ImGui::GetTextLineHeight() + 14.0f;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddRectFilled(pos, ImVec2(pos.x + avail, pos.y + h), Col(kPanel), 3.0f);
    dl->AddRect(pos, ImVec2(pos.x + avail, pos.y + h), Col(kBorder), 3.0f, 0, 1.0f);
    dl->AddLine(ImVec2(pos.x, pos.y + h - 1.0f), ImVec2(pos.x + avail, pos.y + h - 1.0f), Col(kAccent), 1.0f);

    ImFont* font = MonoFont();
    const bool pushed = font && font != ImGui::GetFont();
    if (pushed) ImGui::PushFont(font);
    const ImVec2 stateSize = ImGui::CalcTextSize(state);
    dl->AddText(ImVec2(pos.x + 10.0f, pos.y + 7.0f), Col(kText), title);
    dl->AddText(ImVec2(pos.x + avail - stateSize.x - 10.0f, pos.y + 7.0f), Col(kAccent), state);
    if (pushed) ImGui::PopFont();

    ImGui::Dummy(ImVec2(0.0f, h + 6.0f));
}

void Theme::Divider()
{
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float avail = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddLine(pos, ImVec2(pos.x + avail, pos.y), Col(kBorder), 1.0f);
    dl->AddLine(pos, ImVec2(pos.x + 48.0f, pos.y), Col(kAccent), 2.0f);
    ImGui::Dummy(ImVec2(0.0f, 6.0f));
}

void Theme::SectionHeader(const char* title)
{
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float h = ImGui::GetTextLineHeight();
    const float avail = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddRectFilled(ImVec2(pos.x, pos.y + 2.0f), ImVec2(pos.x + 7.0f, pos.y + h - 2.0f), Col(kAccent), 1.0f);
    dl->AddText(ImVec2(pos.x + 16.0f, pos.y), Col(kText), title);

    const float lineY = pos.y + h + 3.0f;
    dl->AddLine(ImVec2(pos.x, lineY), ImVec2(pos.x + avail, lineY), Col(kBorder), 1.0f);
    dl->AddLine(ImVec2(pos.x, lineY), ImVec2(pos.x + 42.0f, lineY), Col(kAccent), 2.0f);

    ImGui::Dummy(ImVec2(0.0f, h + 8.0f));
}

bool Theme::PrimaryButton(const char* label, const ImVec2& size)
{
    return HudButton(label, size, kAccent, true);
}

bool Theme::DangerButton(const char* label, const ImVec2& size)
{
    return HudButton(label, size, kDanger, false);
}

bool Theme::GhostButton(const char* label, const ImVec2& size)
{
    return HudButton(label, size, kAccentDim, false);
}

void Theme::StatusText(bool ok, const char* text)
{
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float h = ImGui::GetTextLineHeight();
    const ImVec4 color = ok ? kSuccess : kWarn;
    const float r = 5.0f;
    const ImVec2 center(pos.x + r, pos.y + h * 0.5f);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddQuadFilled(
        ImVec2(center.x, center.y - r),
        ImVec2(center.x + r, center.y),
        ImVec2(center.x, center.y + r),
        ImVec2(center.x - r, center.y),
        Col(color));

    ImGui::SetCursorScreenPos(ImVec2(pos.x + 16.0f, pos.y));
    ImGui::TextColored(color, "%s", text);
}
