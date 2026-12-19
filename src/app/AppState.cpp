#include "AppState.h"

#include <cstdio>
#include <ctime>
#include <string>

#include "common/StringUtil.h"

namespace {
// 判断指定 UTF-8 路径是否为可用的普通文件。
bool IsRegularFile(const std::string& utf8Path)
{
    if (utf8Path.empty()) return false;
    const std::wstring wide = Utf8ToWide(utf8Path);
    if (wide.empty()) return false;
    const DWORD attr = GetFileAttributesW(wide.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// 在 PATH 中查找 ffmpeg.exe（宽字符 API，输出 UTF-8）。
bool FindOnPath(char* out, size_t outSize)
{
    const DWORD len = GetEnvironmentVariableW(L"PATH", nullptr, 0);
    if (len == 0) return false;
    std::wstring pathEnv(len, L'\0');
    GetEnvironmentVariableW(L"PATH", &pathEnv[0], len);
    if (pathEnv.size() && pathEnv.back() == L'\0') pathEnv.pop_back();

    size_t start = 0;
    while (start < pathEnv.size())
    {
        const size_t end = pathEnv.find(L';', start);
        const std::wstring dir = pathEnv.substr(start, end == std::wstring::npos
            ? std::wstring::npos : end - start);
        if (!dir.empty())
        {
            const std::wstring candidate = dir + L"\\ffmpeg.exe";
            if (IsRegularFile(WideToUtf8(candidate)))
            {
                const std::string utf8 = WideToUtf8(candidate);
                std::snprintf(out, outSize, "%s", utf8.c_str());
                return true;
            }
        }
        if (end == std::wstring::npos) break;
        start = end + 1;
    }
    return false;
}
} // namespace

AppState::AppState()
{
    // 1) 便携版：优先使用与 ScreenRecorder.exe 同目录的 ffmpeg.exe。
    std::wstring exePath(MAX_PATH, L'\0');
    const DWORD exeLen = GetModuleFileNameW(nullptr, &exePath[0], MAX_PATH);
    if (exeLen > 0 && exeLen < MAX_PATH)
    {
        exePath.resize(exeLen);
        const size_t slash = exePath.find_last_of(L'\\');
        if (slash != std::wstring::npos)
        {
            const std::wstring bundled = exePath.substr(0, slash + 1) + L"ffmpeg.exe";
            if (IsRegularFile(WideToUtf8(bundled)))
            {
                const std::string utf8 = WideToUtf8(bundled);
                std::snprintf(ffmpegPath, sizeof(ffmpegPath), "%s", utf8.c_str());
            }
        }
    }

    // 2) 系统 PATH。
    if (ffmpegPath[0] == '\0')
        FindOnPath(ffmpegPath, sizeof(ffmpegPath));

    // 3) 历史硬编码位置（兼容旧环境）。
    if (ffmpegPath[0] == '\0')
    {
        const char* candidates[] = {
            "C:\\ProgramData\\chocolatey\\bin\\ffmpeg.exe",
            "C:\\ffmpeg\\bin\\ffmpeg.exe"
        };
        for (const char* p : candidates)
        {
            if (IsRegularFile(p))
            {
                std::snprintf(ffmpegPath, sizeof(ffmpegPath), "%s", p);
                break;
            }
        }
    }

    // 4) 兜底：交给 CreateProcess 按 PATH 解析。
    if (ffmpegPath[0] == '\0')
        std::snprintf(ffmpegPath, sizeof(ffmpegPath), "ffmpeg.exe");

    // USERPROFILE 同样用宽字符 API，避免中文用户名乱码。
    std::string profile;
    const DWORD profileLen = GetEnvironmentVariableW(L"USERPROFILE", nullptr, 0);
    if (profileLen > 0)
    {
        std::wstring profileWide(profileLen, L'\0');
        GetEnvironmentVariableW(L"USERPROFILE", &profileWide[0], profileLen);
        if (profileWide.size() && profileWide.back() == L'\0') profileWide.pop_back();
        profile = WideToUtf8(profileWide);
    }
    if (profile.empty()) profile = "C:\\Users\\hujia";

    std::time_t now = std::time(nullptr);
    std::tm tm = {};
    localtime_s(&tm, &now);
    std::snprintf(outputPath, sizeof(outputPath),
        "%s\\Desktop\\recording_%04d%02d%02d_%02d%02d%02d.mp4",
        profile.c_str(),
        tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
        tm.tm_hour, tm.tm_min, tm.tm_sec);
}
