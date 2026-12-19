#include "AppState.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

namespace {
// 判断指定路径是否为可用的普通文件。
bool IsRegularFile(const char* path)
{
    if (!path || path[0] == '\0') return false;
    const DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// 在 PATH 中查找 ffmpeg.exe。
bool FindOnPath(char* out, size_t outSize)
{
    char* pathEnv = nullptr;
    if (_dupenv_s(&pathEnv, nullptr, "PATH") != 0 || !pathEnv) return false;
    const std::string path(pathEnv);
    free(pathEnv);
    size_t start = 0;
    while (start < path.size())
    {
        const size_t end = path.find(';', start);
        const std::string dir = path.substr(start, end == std::string::npos
            ? std::string::npos : end - start);
        if (!dir.empty())
        {
            const std::string candidate = dir + "\\ffmpeg.exe";
            if (IsRegularFile(candidate.c_str()))
            {
                std::snprintf(out, outSize, "%s", candidate.c_str());
                return true;
            }
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return false;
}
} // namespace

AppState::AppState()
{
    // 1) 便携版：优先使用与 ScreenRecorder.exe 同目录的 ffmpeg.exe。
    char exePath[MAX_PATH] = {};
    const DWORD exeLen = GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    if (exeLen > 0 && exeLen < MAX_PATH)
    {
        char* slash = std::strrchr(exePath, '\\');
        if (slash) *(slash + 1) = '\0';
        const std::string bundled = std::string(exePath) + "ffmpeg.exe";
        if (IsRegularFile(bundled.c_str()))
            std::snprintf(ffmpegPath, sizeof(ffmpegPath), "%s", bundled.c_str());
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

    char profile[MAX_PATH] = {};
    GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH);
    std::time_t now = std::time(nullptr);
    std::tm tm = {};
    localtime_s(&tm, &now);
    std::snprintf(outputPath, sizeof(outputPath),
        "%s\\Desktop\\recording_%04d%02d%02d_%02d%02d%02d.mp4",
        profile[0] ? profile : "C:\\Users\\hujia",
        tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
        tm.tm_hour, tm.tm_min, tm.tm_sec);
}
