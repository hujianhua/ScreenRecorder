#include "MonitorEnumerator.h"

#include <cstdio>
#include <utility>

namespace {
BOOL CALLBACK MonitorProc(HMONITOR hmon, HDC, LPRECT, LPARAM lparam)
{
    auto* list = reinterpret_cast<std::vector<MonitorInfo>*>(lparam);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hmon, &mi)) return TRUE;

    MonitorInfo info;
    info.rect = mi.rcMonitor;
    info.primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    const int w = static_cast<int>(mi.rcMonitor.right - mi.rcMonitor.left);
    const int h = static_cast<int>(mi.rcMonitor.bottom - mi.rcMonitor.top);
    char buf[128] = {};
    if (info.primary)
        std::snprintf(buf, sizeof(buf), "（主显示器）%dx%d", w, h);
    else
        std::snprintf(buf, sizeof(buf), "%dx%d", w, h);
    info.name = buf;
    list->push_back(info);
    return TRUE;
}
} // namespace

std::vector<MonitorInfo> EnumMonitors()
{
    std::vector<MonitorInfo> list;
    EnumDisplayMonitors(nullptr, nullptr, MonitorProc, reinterpret_cast<LPARAM>(&list));
    // 主显示器排在最前，其余保持系统枚举顺序。
    for (size_t i = 0; i < list.size(); ++i)
    {
        if (!list[i].primary) continue;
        if (i != 0) std::swap(list[0], list[i]);
        break;
    }
    for (size_t i = 0; i < list.size(); ++i)
    {
        char prefix[32] = {};
        std::snprintf(prefix, sizeof(prefix), "显示器 %zu ", i + 1);
        list[i].name = prefix + list[i].name;
    }
    return list;
}
