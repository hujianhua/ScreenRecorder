#include "StringUtil.h"

#include <windows.h>

std::string WideToUtf8(const std::wstring& src)
{
    if (src.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, src.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, src.c_str(), -1, &out[0], len, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& src)
{
    if (src.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, src.c_str(), -1, nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, src.c_str(), -1, &out[0], len);
    return out;
}
