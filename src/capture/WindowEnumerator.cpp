#include "WindowEnumerator.h"

#include <windows.h>

#include <algorithm>
#include <set>

#include "common/StringUtil.h"

std::vector<std::string> EnumTopLevelWindowTitles()
{
    struct Context { std::vector<std::string> titles; std::set<std::string> seen; };
    Context ctx;

    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        auto* c = reinterpret_cast<Context*>(lParam);
        if (!IsWindowVisible(hwnd)) return TRUE;
        int len = GetWindowTextLengthW(hwnd);
        if (len <= 0) return TRUE;
        std::wstring title(len + 1, L'\0');
        GetWindowTextW(hwnd, &title[0], len + 1);
        if (title.empty()) return TRUE;
        std::string utf8 = WideToUtf8(title);
        if (c->seen.insert(utf8).second) c->titles.push_back(utf8);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    std::sort(ctx.titles.begin(), ctx.titles.end());
    return ctx.titles;
}
