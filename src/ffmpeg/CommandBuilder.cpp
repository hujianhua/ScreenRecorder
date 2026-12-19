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

std::string BuildFfmpegCommand(const RecorderConfig& cfg)
{
    std::string cmd = "\"" + cfg.ffmpegPath + "\"";
    AppendArg(cmd, "-y");
    AppendArg(cmd, "-hide_banner");
    AppendArg(cmd, "-loglevel");
    AppendArg(cmd, "info");

    AppendArg(cmd, "-f");
    AppendArg(cmd, "gdigrab");
    AppendArg(cmd, "-framerate");
    AppendArg(cmd, std::to_string(cfg.fps));
    AppendArg(cmd, "-draw_mouse");
    AppendArg(cmd, cfg.drawMouse ? "1" : "0");

    // 全屏与自定义区域都显式指定捕获范围；全屏用主显示器尺寸，避免误抓整个虚拟桌面。
    if (cfg.mode != RecorderConfig::Mode::Window)
    {
        AppendArg(cmd, "-offset_x");
        AppendArg(cmd, std::to_string(cfg.regionX));
        AppendArg(cmd, "-offset_y");
        AppendArg(cmd, std::to_string(cfg.regionY));
        AppendArg(cmd, "-video_size");
        AppendArg(cmd, std::to_string(cfg.regionW) + "x" + std::to_string(cfg.regionH));
    }

    std::string input = (cfg.mode == RecorderConfig::Mode::Window)
        ? "title=" + cfg.windowTitle : "desktop";
    AppendArg(cmd, "-i");
    AppendArg(cmd, input);

    AppendArg(cmd, "-f");
    AppendArg(cmd, "s16le");
    AppendArg(cmd, "-ar");
    AppendArg(cmd, "48000");
    AppendArg(cmd, "-ac");
    AppendArg(cmd, "2");
    AppendArg(cmd, "-i");
    AppendArg(cmd, cfg.audioInput.empty() ? "pipe:0" : cfg.audioInput);

    AppendArg(cmd, "-vf");
    AppendArg(cmd, "scale=trunc(iw/2)*2:trunc(ih/2)*2");
    AppendArg(cmd, "-map");
    AppendArg(cmd, "0:v:0");
    AppendArg(cmd, "-map");
    AppendArg(cmd, "1:a:0");

    AppendArg(cmd, "-c:v");
    AppendArg(cmd, "libx264");
    AppendArg(cmd, "-preset");
    AppendArg(cmd, "veryfast");
    AppendArg(cmd, "-crf");
    AppendArg(cmd, std::to_string(cfg.crf));
    AppendArg(cmd, "-pix_fmt");
    AppendArg(cmd, "yuv420p");

    AppendArg(cmd, "-c:a");
    AppendArg(cmd, "aac");
    AppendArg(cmd, "-b:a");
    AppendArg(cmd, "128k");
    // 音频来自命名管道；停止时断开管道形成 EOF，-shortest 让 ffmpeg 正常收尾并写入 moov。
    AppendArg(cmd, "-shortest");
    AppendArg(cmd, "-movflags");
    AppendArg(cmd, "+faststart");
    AppendArg(cmd, cfg.outputPath);
    return cmd;
}
