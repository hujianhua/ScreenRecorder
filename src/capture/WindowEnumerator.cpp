#include "WindowEnumerator.h"

#include <windows.h>
#include <dwmapi.h>

#include <algorithm>
#include <cstdint>

#include "common/StringUtil.h"

std::vector<WindowInfo> EnumCapturableWindows()
{
    struct Context
    {
        std::vector<WindowInfo> list;
        DWORD pid = 0;
    };
    Context ctx;
    ctx.pid = GetCurrentProcessId();

    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        auto* c = reinterpret_cast<Context*>(lParam);

        if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) return TRUE;

        // 跳过被 DWM 隐藏（cloaked）的窗口，例如挂起的 UWP 应用或隐藏的代理窗口。
        DWORD cloaked = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) &&
            cloaked != 0)
            return TRUE;

        if (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;

        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == c->pid) return TRUE; // 不列出本程序自己的窗口

        const int len = GetWindowTextLengthW(hwnd);
        if (len <= 0) return TRUE;
        std::wstring title(static_cast<size_t>(len) + 1, L'\0');
        const int copied = GetWindowTextW(hwnd, &title[0], len + 1);
        title.resize(copied > 0 ? static_cast<size_t>(copied) : 0);
        if (title.empty()) return TRUE;

        RECT cr{};
        if (!GetClientRect(hwnd, &cr)) return TRUE;
        const int w = cr.right - cr.left;
        const int h = cr.bottom - cr.top;
        if (w < 100 || h < 60) return TRUE;

        WindowInfo info;
        info.hwnd = hwnd;
        info.title = WideToUtf8(title);
        info.width = w;
        info.height = h;
        c->list.push_back(std::move(info));
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    std::sort(ctx.list.begin(), ctx.list.end(), [](const WindowInfo& a, const WindowInfo& b) {
        if (a.title != b.title) return a.title < b.title;
        if (a.width != b.width) return a.width > b.width;
        return reinterpret_cast<uintptr_t>(a.hwnd) < reinterpret_cast<uintptr_t>(b.hwnd);
    });
    return ctx.list;
}
