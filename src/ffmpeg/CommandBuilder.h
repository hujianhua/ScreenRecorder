#pragma once

#include <string>

#include "recorder/RecorderConfig.h"

// 构造纯视频录制命令：gdigrab → libx264 → 临时 MP4（全屏 / 自定义区域）。
// 音频不再进入 ffmpeg 输入，避免流探测阻塞与实时管道反压。
std::string BuildVideoCommand(const RecorderConfig& cfg, const std::string& videoPath);

// 构造“指定窗口”模式的纯视频录制命令：C++ 侧 PrintWindow 抓帧后以 BGRA rawvideo
// 经标准输入送入 ffmpeg，由 libx264 编码到临时 MP4。width/height 为偶数客户区尺寸。
std::string BuildWindowVideoCommand(const RecorderConfig& cfg, const std::string& videoPath,
    int width, int height);

// 构造停止后的混流命令：拷贝视频流、把 WAV 音频编码为 AAC，并补齐/裁剪到视频长度。
std::string BuildMuxCommand(const std::string& ffmpegPath, const std::string& videoPath,
    const std::string& audioPath, const std::string& outputPath);
