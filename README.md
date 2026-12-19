# ScreenRecorder

Windows 平台的轻量级录屏工具。使用 Dear ImGui 绘制界面，ffmpeg 负责视频采集与 H.264 编码，WASAPI 负责系统声音环回与麦克风采集。

## 功能

- 三种采集模式：全屏、自定义区域（鼠标拖拽框选）、指定窗口（自动枚举窗口标题）
- 系统声音环回 + 麦克风双路采集，重采样为 48 kHz 立体声后混音
- MP4 / H.264 视频 + AAC 音频，`+faststart` 便于直接分享
- 可调帧率（10–60）、CRF 画质、鼠标指针显示开关
- 录制计时、ffmpeg 实时日志、录制期间锁定设置项

## 技术栈

| 层次 | 实现 |
| --- | --- |
| 界面 | Dear ImGui + Win32 + DirectX 11 |
| 视频 | ffmpeg `gdigrab` 采集 + `libx264` 编码 |
| 音频 | WASAPI 环回/麦克风采集，C++ 混音为 s16le 经管道送入 ffmpeg |
| 构建 | C++17 / MSVC 2022 / CMake 3.20+ |

## 目录结构

```text
ScreenRecorder/
├── CMakeLists.txt              # 构建配置
├── build.bat                   # Windows 一键构建并启动
├── src/
│   ├── main.cpp                # 程序入口与主循环
│   ├── app/                    # UI 状态与 ImGui 绘制
│   ├── audio/                  # WASAPI 设备枚举、采集与混音
│   ├── capture/                # 区域框选覆盖层、顶层窗口枚举
│   ├── common/                 # 线程安全日志队列、编码转换
│   ├── ffmpeg/                 # ffmpeg 命令行构造
│   ├── platform/               # Win32 窗口与 DirectX 11 渲染
│   └── recorder/               # 录制流程编排
└── third_party/imgui/          # 内置 Dear ImGui 源码及 LICENSE
```

## 构建

环境要求：

- Windows 10 或更高版本
- Visual Studio 2022 C++ Build Tools（含 Windows 10/11 SDK）
- CMake 3.20 或更高版本
- 本机可访问的 `ffmpeg.exe`（需包含 `libx264` 编码器）

最简单方式：

```bat
build.bat
```

脚本会自动配置 CMake、编译 Release 版本并启动程序。也可手动执行：

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\ScreenRecorder.exe
```

程序首次启动时会探测常见 ffmpeg 安装路径；若未找到，请在界面中手动填写 `ffmpeg.exe` 的完整路径。

## 使用

1. 选择采集范围：全屏 / 自定义区域 / 指定窗口。
2. 按需开启系统声音与麦克风，并选择对应设备。
3. 设置帧率、画质与输出文件路径。
4. 点击「开始录制」，完成后点击「停止录制」；ffmpeg 会正常封装 MP4。

## 已知限制

- `gdigrab` 对部分 UWP/游戏窗口可能捕获为黑屏；此类场景需要 Windows Graphics Capture 后端。
- 多显示器按虚拟桌面坐标处理；区域宽高会自动取偶数以兼容 H.264。
- 系统声音默认环回系统默认输出设备；选择具体设备时捕获的是该设备的播放内容。
- 当前版本未实现暂停、热键与系统托盘控制。

## 依赖与许可

- 本项目采用 [MIT License](LICENSE)。
- 内置的 Dear ImGui 采用 MIT License，见 `third_party/imgui/LICENSE.txt`。
- 本项目不分发 ffmpeg 二进制。请自行安装 ffmpeg 并遵守其对应构建的许可证。

## 贡献

Issues 与 Pull Requests 欢迎。提交前请确保 Release 构建通过，并保持源码分层结构。
