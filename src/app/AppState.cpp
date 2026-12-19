#include "AppState.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>

AppState::AppState()
{
    const char* candidates[] = {
        "C:\\ProgramData\\chocolatey\\bin\\ffmpeg.exe",
        "C:\\ffmpeg\\bin\\ffmpeg.exe"
    };
    for (const char* p : candidates)
    {
        if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES)
        {
            std::snprintf(ffmpegPath, sizeof(ffmpegPath), "%s", p);
            break;
        }
    }
    if (ffmpegPath[0] == '\0') std::snprintf(ffmpegPath, sizeof(ffmpegPath), "ffmpeg.exe");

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
