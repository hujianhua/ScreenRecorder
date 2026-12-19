#include "CommandBuilder.h"

namespace {
// Windows CreateProcess 命令行参数转义：仅含空格时加引号，并正确处理反斜杠与引号。
void AppendArg(std::string& cmd, const std::string& arg)
{
    cmd += ' ';
    bool quote = arg.empty() || arg.find_first_of(" \t") != std::string::npos;
    if (!quote) { cmd += arg; return; }

    cmd += '"';
    for (size_t i = 0; i < arg.size();)
    {
        size_t bs = 0;
        while (i < arg.size() && arg[i] == '\\') { ++bs; ++i; }
        if (i == arg.size()) { cmd.append(bs * 2, '\\'); break; }
        if (arg[i] == '"')
        {
            cmd.append(bs * 2 + 1, '\\');
            cmd += '"';
        }
        else
        {
            cmd.append(bs, '\\');
            cmd += arg[i];
        }
        ++i;
    }
    cmd += '"';
}
} // namespace

std::string BuildVideoCommand(const RecorderConfig& cfg, const std::string& videoPath)
{
    std::string cmd = "\"" + cfg.ffmpegPath + "\"";
    AppendArg(cmd, "-y");
    AppendArg(cmd, "-hide_banner");
    AppendArg(cmd, "-loglevel");
    AppendArg(cmd, "info");

    // 解耦采集与编码，给编码线程留出缓冲余量。
    AppendArg(cmd, "-thread_queue_size");
    AppendArg(cmd, "1024");
    AppendArg(cmd, "-f");
    AppendArg(cmd, "gdigrab");
    AppendArg(cmd, "-framerate");
    AppendArg(cmd, std::to_string(cfg.fps));
    AppendArg(cmd, "-draw_mouse");
    AppendArg(cmd, cfg.drawMouse ? "1" : "0");

    // 全屏与自定义区域都显式指定捕获范围；全屏可为单个显示器或整个虚拟桌面。
    if (cfg.mode != RecorderConfig::Mode::Window)
    {
        AppendArg(cmd, "-offset_x");
        AppendArg(cmd, std::to_string(cfg.regionX));
        AppendArg(cmd, "-offset_y");
        AppendArg(cmd, std::to_string(cfg.regionY));
        AppendArg(cmd, "-video_size");
        AppendArg(cmd, std::to_string(cfg.regionW) + "x" + std::to_string(cfg.regionH));
    }

    AppendArg(cmd, "-i");
    AppendArg(cmd, "desktop");

    AppendArg(cmd, "-vf");
    AppendArg(cmd, "scale=trunc(iw/2)*2:trunc(ih/2)*2");
    AppendArg(cmd, "-map");
    AppendArg(cmd, "0:v:0");

    AppendArg(cmd, "-c:v");
    AppendArg(cmd, "libx264");
    AppendArg(cmd, "-preset");
    AppendArg(cmd, "veryfast");
    AppendArg(cmd, "-crf");
    AppendArg(cmd, std::to_string(cfg.crf));
    AppendArg(cmd, "-pix_fmt");
    AppendArg(cmd, "yuv420p");

    AppendArg(cmd, videoPath);
    return cmd;
}

std::string BuildWindowVideoCommand(const RecorderConfig& cfg, const std::string& videoPath,
    int width, int height)
{
    std::string cmd = "\"" + cfg.ffmpegPath + "\"";
    AppendArg(cmd, "-y");
    AppendArg(cmd, "-hide_banner");
    AppendArg(cmd, "-loglevel");
    AppendArg(cmd, "info");

    // 视频由 C++ 侧抓帧后经 stdin 以原始 BGRA 帧送入，不需要 gdigrab。
    AppendArg(cmd, "-f");
    AppendArg(cmd, "rawvideo");
    AppendArg(cmd, "-pix_fmt");
    AppendArg(cmd, "bgra");
    AppendArg(cmd, "-video_size");
    AppendArg(cmd, std::to_string(width) + "x" + std::to_string(height));
    AppendArg(cmd, "-framerate");
    AppendArg(cmd, std::to_string(cfg.fps));
    AppendArg(cmd, "-i");
    AppendArg(cmd, "pipe:0");

    AppendArg(cmd, "-an");
    AppendArg(cmd, "-map");
    AppendArg(cmd, "0:v:0");
    AppendArg(cmd, "-vf");
    AppendArg(cmd, "scale=trunc(iw/2)*2:trunc(ih/2)*2");
    AppendArg(cmd, "-c:v");
    AppendArg(cmd, "libx264");
    AppendArg(cmd, "-preset");
    AppendArg(cmd, "veryfast");
    AppendArg(cmd, "-crf");
    AppendArg(cmd, std::to_string(cfg.crf));
    AppendArg(cmd, "-pix_fmt");
    AppendArg(cmd, "yuv420p");

    AppendArg(cmd, videoPath);
    return cmd;
}

std::string BuildMuxCommand(const std::string& ffmpegPath, const std::string& videoPath,
    const std::string& audioPath, const std::string& outputPath)
{
    std::string cmd = "\"" + ffmpegPath + "\"";
    AppendArg(cmd, "-y");
    AppendArg(cmd, "-hide_banner");
    AppendArg(cmd, "-loglevel");
    AppendArg(cmd, "warning");

    AppendArg(cmd, "-i");
    AppendArg(cmd, videoPath);
    AppendArg(cmd, "-i");
    AppendArg(cmd, audioPath);

    AppendArg(cmd, "-map");
    AppendArg(cmd, "0:v:0");
    AppendArg(cmd, "-map");
    AppendArg(cmd, "1:a:0");

    // 视频流直接拷贝，不重新编码；音频编码为 AAC。
    AppendArg(cmd, "-c:v");
    AppendArg(cmd, "copy");
    AppendArg(cmd, "-c:a");
    AppendArg(cmd, "aac");
    AppendArg(cmd, "-b:a");
    AppendArg(cmd, "128k");

    // apad 把音频补成无限长，-shortest 以视频结束时刻截断，保证时长严格等于画面长度。
    AppendArg(cmd, "-af");
    AppendArg(cmd, "apad");
    AppendArg(cmd, "-shortest");

    AppendArg(cmd, "-movflags");
    AppendArg(cmd, "+faststart");
    AppendArg(cmd, outputPath);
    return cmd;
}
