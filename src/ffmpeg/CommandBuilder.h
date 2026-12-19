#pragma once

#include <string>

#include "recorder/RecorderConfig.h"

// 根据录制配置构造 ffmpeg 命令行：gdigrab 视频输入 + s16le 管道音频输入 → MP4/H.264。
std::string BuildFfmpegCommand(const RecorderConfig& cfg);
