#include "RegionSelector.h"

#include <windowsx.h>

#include <algorithm>
#include <cstdio>
#include <cwchar>

// 半透明遮罩覆盖整个虚拟桌面，鼠标拖拽框选录制区域。
// 注意：不能再使用 LWA_COLORKEY 把黑色键控为透明——未绘制的客户区就是黑色，
// 会被系统整窗判定为“点击穿透”，鼠标事件根本到不了本窗口。
// 这里只用 LWA_ALPHA 整体半透明，所有像素都参与命中测试，并在 WM_PAINT 里自绘遮罩。
namespace {
constexpr COLORREF kBackdrop      = RGB(6, 12, 22);
constexpr COLORREF kSelectionFill = RGB(12, 40, 72);
constexpr COLORREF kAccent        = RGB(56, 189, 248);
constexpr COLORREF kAccentDim     = RGB(30, 110, 156);
constexpr COLORREF kTextPrimary   = RGB(232, 242, 252);
constexpr COLORREF kTextMuted     = RGB(140, 172, 200);
constexpr BYTE kOverlayAlpha      = 168;

struct SelectionState
{
    HWND hwnd = nullptr;
    int originX = 0; // 客户区坐标
    int originY = 0;
    int curX = 0;
    int curY = 0;
    bool dragging = false;
    bool done = false;
    RECT result{}; // 虚拟屏幕坐标
};

bool g_classRegistered = false;

void FillRectColor(HDC dc, int l, int t, int r, int b, COLORREF color)
{
    RECT rc{ l, t, r, b };
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &rc, brush);
    DeleteObject(brush);
}

void DrawTextOut(HDC dc, int x, int y, const wchar_t* text, COLORREF color)
{
    SetTextColor(dc, color);
    TextOutW(dc, x, y, text, static_cast<int>(wcslen(text)));
}

int MeasureTextWidth(HDC dc, const wchar_t* text)
{
    SIZE size{};
    GetTextExtentPoint32W(dc, text, static_cast<int>(wcslen(text)), &size);
    return size.cx;
}

void PaintOverlay(HWND hwnd, HDC dc, const SelectionState* st)
{
    RECT client{};
    GetClientRect(hwnd, &client);
    const int w = client.right - client.left;
    const int h = client.bottom - client.top;
    if (w <= 0 || h <= 0) return;

    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
    HBITMAP oldBmp = static_cast<HBITMAP>(SelectObject(mem, bmp));

    HFONT font = CreateFontW(-20, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    HFONT oldFont = static_cast<HFONT>(SelectObject(mem, font));
    SetBkMode(mem, TRANSPARENT);

    FillRectColor(mem, 0, 0, w, h, kBackdrop);

    // 顶部操作提示：以主显示器为中心摆放（主屏可能不在虚拟桌面左上角）。
    const wchar_t* hint = L"拖拽鼠标框选录制区域 · 松开确认 · Esc / 右键取消";
    const int hintW = MeasureTextWidth(mem, hint);
    RECT hintMonitor{ 0, 0, w, h };
    POINT origin{ 0, 0 };
    HMONITOR primary = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = { sizeof(mi) };
    if (primary && GetMonitorInfoW(primary, &mi))
    {
        const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
        const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        hintMonitor.left = mi.rcMonitor.left - vx;
        hintMonitor.top = mi.rcMonitor.top - vy;
        hintMonitor.right = mi.rcMonitor.right - vx;
        hintMonitor.bottom = mi.rcMonitor.bottom - vy;
    }
    const int hintX = (hintMonitor.left + hintMonitor.right - hintW) / 2;
    const int hintY = hintMonitor.top + 28;
    DrawTextOut(mem, hintX, hintY, hint, kTextMuted);

    if (st && st->dragging)
    {
        const int left = std::min(st->originX, st->curX);
        const int top = std::min(st->originY, st->curY);
        const int right = std::max(st->originX, st->curX);
        const int bottom = std::max(st->originY, st->curY);
        const int selW = right - left;
        const int selH = bottom - top;

        if (selW > 1 && selH > 1)
        {
            // 选区填充 + 描边
            FillRectColor(mem, left, top, right, bottom, kSelectionFill);
            HBRUSH hollow = static_cast<HBRUSH>(GetStockObject(HOLLOW_BRUSH));
            HPEN pen = CreatePen(PS_SOLID, 3, kAccent);
            HPEN oldPen = static_cast<HPEN>(SelectObject(mem, pen));
            HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(mem, hollow));
            Rectangle(mem, left, top, right, bottom);
            SelectObject(mem, oldPen);
            SelectObject(mem, oldBrush);
            DeleteObject(pen);

            // 四角定位标记
            const int mark = 10;
            const int t = 4;
            auto corner = [&](int x, int y, int dx, int dy)
            {
                FillRectColor(mem, x, y, x + dx, y + dy, kAccent);
            };
            corner(left, top, mark, t);
            corner(left, top, t, mark);
            corner(right - mark, top, mark, t);
            corner(right - t, top, t, mark);
            corner(left, bottom - t, mark, t);
            corner(left, bottom - mark, t, mark);
            corner(right - mark, bottom - t, mark, t);
            corner(right - t, bottom - mark, t, mark);

            // 尺寸读数（优先放在选区上方，空间不足时放到下方）
            wchar_t label[64] = {};
            std::swprintf(label, 64, L"%d × %d", selW, selH);
            const int labelW = MeasureTextWidth(mem, label);
            const int labelH = 26;
            int lx = left;
            int ly = top - labelH - 10;
            if (ly < 64) ly = bottom + 10;
            if (ly + labelH > h) ly = top + 10;
            if (lx + labelW + 20 > w) lx = std::max(0, w - labelW - 20);
            FillRectColor(mem, lx, ly, lx + labelW + 20, ly + labelH, kAccentDim);
            DrawTextOut(mem, lx + 10, ly + 2, label, kTextPrimary);
        }
        else
        {
            // 刚按下尚未拖动：显示起点十字
            FillRectColor(mem, st->curX - 8, st->curY, st->curX + 9, st->curY + 1, kAccent);
            FillRectColor(mem, st->curX, st->curY - 8, st->curX + 1, st->curY + 9, kAccent);
        }
    }

    BitBlt(dc, 0, 0, w, h, mem, 0, 0, SRCCOPY);

    SelectObject(mem, oldFont);
    DeleteObject(font);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

LRESULT CALLBACK SelectionWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    auto* st = reinterpret_cast<SelectionState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_LBUTTONDOWN:
        if (st)
        {
            st->dragging = true;
            st->originX = st->curX = GET_X_LPARAM(lParam);
            st->originY = st->curY = GET_Y_LPARAM(lParam);
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (st && st->dragging)
        {
            st->curX = GET_X_LPARAM(lParam);
            st->curY = GET_Y_LPARAM(lParam);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (st && st->dragging)
        {
            st->dragging = false;
            st->curX = GET_X_LPARAM(lParam);
            st->curY = GET_Y_LPARAM(lParam);
            const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
            const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
            const int left = std::min(st->originX, st->curX);
            const int top = std::min(st->originY, st->curY);
            const int right = std::max(st->originX, st->curX);
            const int bottom = std::max(st->originY, st->curY);
            st->result.left = left + vx;
            st->result.top = top + vy;
            st->result.right = right + vx;
            st->result.bottom = bottom + vy;
            st->done = true;
            if (GetCapture() == hwnd) ReleaseCapture();
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_RBUTTONDOWN:
        if (st)
        {
            st->dragging = false;
            st->result = { 0, 0, 0, 0 };
            st->done = true;
            if (GetCapture() == hwnd) ReleaseCapture();
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE)
        {
            if (st)
            {
                st->dragging = false;
                st->result = { 0, 0, 0, 0 };
                st->done = true;
                if (GetCapture() == hwnd) ReleaseCapture();
            }
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        PaintOverlay(hwnd, dc, st);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        // 保证模态循环一定退出（例如被外部销毁）。
        if (st && !st->done)
        {
            st->done = true;
            st->result = { 0, 0, 0, 0 };
        }
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}
} // namespace

bool SelectScreenRegion(HWND parent, RECT& out)
{
    const wchar_t* cls = L"ScreenRecorderRegionSelector";
    if (!g_classRegistered)
    {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = SelectionWndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32515)); // IDC_CROSS
        wc.lpszClassName = cls;
        if (!RegisterClassExW(&wc)) return false;
        g_classRegistered = true;
    }

    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int cx = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int cy = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (cx <= 0 || cy <= 0) return false;

    SelectionState state;
    HWND hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        cls, L"", WS_POPUP, vx, vy, cx, cy, parent, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd) return false;
    state.hwnd = hwnd;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state));
    // 仅整体半透明，不做色键，避免整窗点击穿透。
    SetLayeredWindowAttributes(hwnd, 0, kOverlayAlpha, LWA_ALPHA);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    UpdateWindow(hwnd);

    MSG msg;
    while (!state.done)
    {
        if (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        else
        {
            Sleep(10);
        }
    }

    if (state.result.right - state.result.left >= 16 &&
        state.result.bottom - state.result.top >= 16)
    {
        out = state.result;
        return true;
    }
    return false;
}
