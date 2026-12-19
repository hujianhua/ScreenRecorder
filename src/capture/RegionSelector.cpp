#include "RegionSelector.h"

#include <windowsx.h>

#include <algorithm>
#include <cmath>

namespace {
struct SelectionState
{
    HWND hwnd = nullptr;
    int originX = 0;
    int originY = 0;
    int screenX = 0;
    int screenY = 0;
    int width = 0;
    int height = 0;
    bool dragging = false;
    bool done = false;
    RECT result{};
};

LRESULT CALLBACK SelectionWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    auto* st = reinterpret_cast<SelectionState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);

    switch (msg)
    {
    case WM_LBUTTONDOWN:
        if (st)
        {
            st->dragging = true;
            st->originX = GET_X_LPARAM(lParam) + vx;
            st->originY = GET_Y_LPARAM(lParam) + vy;
            st->width = st->height = 0;
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (st && st->dragging)
        {
            st->screenX = GET_X_LPARAM(lParam) + vx;
            st->screenY = GET_Y_LPARAM(lParam) + vy;
            st->width = std::abs(st->screenX - st->originX);
            st->height = std::abs(st->screenY - st->originY);
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (st && st->dragging)
        {
            st->dragging = false;
            st->screenX = GET_X_LPARAM(lParam) + vx;
            st->screenY = GET_Y_LPARAM(lParam) + vy;
            st->result.left = std::min(st->originX, st->screenX);
            st->result.top = std::min(st->originY, st->screenY);
            st->result.right = std::max(st->originX, st->screenX);
            st->result.bottom = std::max(st->originY, st->screenY);
            st->done = true;
            ReleaseCapture();
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE)
        {
            if (st) { st->done = true; st->result = { 0, 0, 0, 0 }; }
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        if (st && st->dragging && st->width > 1 && st->height > 1)
        {
            int left = std::min(st->originX, st->screenX) - vx;
            int top = std::min(st->originY, st->screenY) - vy;
            HPEN pen = CreatePen(PS_SOLID, 3, RGB(255, 255, 255));
            HBRUSH brush = CreateSolidBrush(RGB(30, 110, 220));
            HPEN oldPen = static_cast<HPEN>(SelectObject(dc, pen));
            HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(dc, brush));
            Rectangle(dc, left, top, left + st->width, top + st->height);
            SelectObject(dc, oldPen);
            SelectObject(dc, oldBrush);
            DeleteObject(pen);
            DeleteObject(brush);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}
} // namespace

bool SelectScreenRegion(HWND parent, RECT& out)
{
    static bool registered = false;
    const wchar_t* cls = L"ScreenRecorderRegionSelector";
    if (!registered)
    {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = SelectionWndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32515)); // IDC_CROSS
        wc.lpszClassName = cls;
        if (!RegisterClassExW(&wc)) return false;
        registered = true;
    }

    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int cx = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int cy = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    SelectionState state;
    HWND hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST,
        cls, L"", WS_POPUP, vx, vy, cx, cy, parent, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd) return false;
    state.hwnd = hwnd;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state));
    SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 180, LWA_COLORKEY | LWA_ALPHA);
    ShowWindow(hwnd, SW_SHOW);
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
