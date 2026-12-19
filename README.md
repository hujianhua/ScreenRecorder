# ScreenRecorder

Windows 平台的轻量级录屏工具。使用 Dear ImGui 绘制界面，ffmpeg 负责视频采集与 H.264 编码，WASAPI 负责系统声音环回与麦克风采集。

## 功能

- 三种采集模式：全屏（所有显示器合并或指定单块显示器）、自定义区域（鼠标拖拽框选）、指定窗口（列出可见窗口，按窗口句柄抓取客户区，被遮挡也可录制）
- 系统声音环回 + 麦克风双路采集，重采样为 48 kHz 立体声后混音
- MP4 / H.264 视频 + AAC 音频，`+faststart` 便于直接分享
- 可调帧率（10–60）、CRF 画质、鼠标指针显示开关
- 录制计时、ffmpeg 实时日志、录制期间锁定设置项
- HUD 仪表风格界面：低对比度网格、青蓝信号色、等宽状态读数与描边式控制按钮

## 技术栈

| 层次 | 实现 |
| --- | --- |
| 界面 | Dear ImGui + Win32 + DirectX 11（HUD 仪表主题） |
| 视频 | 全屏 / 区域：ffmpeg `gdigrab` 采集；指定窗口：`PrintWindow(PW_RENDERFULLCONTENT)` 抓客户区帧，经 stdin 以 BGRA rawvideo 送入 ffmpeg 编码；统一 `libx264` 编码 |
| 音频 | WASAPI 环回/麦克风采集，C++ 混音写入 48 kHz WAV；停止后由 ffmpeg 混入视频（视频流直接拷贝） |
| 构建 | C++17 / MSVC 2022 / CMake 3.20+ |

## 目录结构

```text
ScreenRecorder/
├── CMakeLists.txt              # 构建配置
├── build.bat                   # Windows 一键构建并启动
├── publish.bat                 # 生成便携分发包到 dist/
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

程序启动时按以下顺序探测 ffmpeg：① 与 `ScreenRecorder.exe` 同目录 → ② 系统 PATH → ③ 常见安装路径。若均未找到，可在界面「输出」区的 `ffmpeg 可执行文件` 输入框中手动填写，或点击「浏览...」选择。状态提示会显示是否找到。

## 便携分发

运行 `publish.bat` 会在 `dist/` 生成可直接拷到其他 Windows 机器使用的完整包：

```bat
publish.bat
```

`dist/` 内容：

```text
dist/
├── ScreenRecorder.exe          # 主程序（静态链接 CRT，无需 VC++ Redistributable）
├── ffmpeg.exe                  # 约 95 MB，需含 gdigrab + libx264 + aac
├── README.txt
├── LICENSE-ScreenRecorder.txt  # MIT
└── LICENSE-ffmpeg-GPL.txt      # ffmpeg 的 GPL 许可证
```

脚本会自动跳过 Chocolatey 的 shim（`bin\ffmpeg.exe`，约 384 KB），复制真实二进制。将整个 `dist` 文件夹拷到目标机器即可运行，无需安装。若目标机器已有 ffmpeg，也可只分发 `ScreenRecorder.exe`，在界面中指定其路径。

**许可注意**：ffmpeg 的某些构建（含 `libx264`）采用 GPL。以独立进程方式调用时，主程序仍可保持 MIT 许可，但分发的 ffmpeg 二进制须附带其许可证与源码获取途径，见 `LICENSE-ffmpeg-GPL.txt`。

## 使用

1. 选择采集范围：全屏（可在「录制显示器」中选「所有显示器（合并）」或单块显示器）/ 自定义区域 / 指定窗口（在下拉列表中选窗口，点「刷新」重新枚举；列表只包含当前可见、未最小化的窗口，按客户区尺寸显示）。
2. 按需开启系统声音与麦克风，并选择对应设备。
3. 设置帧率、画质与输出文件路径。
4. 点击「开始录制」，完成后点击「停止录制」；程序会先结束视频采集，再把音频与视频混流封装为 MP4。

说明：指定窗口模式不依赖窗口标题，而是直接持有目标窗口句柄并逐帧抓取客户区，因此可避免 Electron 等应用存在同名隐藏窗口时抓到错误窗口的问题，目标窗口被其他窗口遮挡时也能正常录制。若目标窗口处于最小化状态，开始录制时会先尝试自动还原；录制过程中目标窗口被最小化或关闭，画面会冻结在最后一帧并在日志中提示。

## 已知限制

- 指定窗口模式基于 `PrintWindow`，对独占全屏 / 硬件加速渲染的游戏或受保护的视频内容可能抓到黑屏或空帧；此类场景需要 Windows Graphics Capture 后端。全屏 / 区域模式仍使用 `gdigrab`，对部分 UWP / 游戏窗口同样可能黑屏。
- 多显示器按虚拟桌面坐标处理；区域与窗口客户区宽高会自动取偶数以兼容 H.264。
- 系统声音默认环回系统默认输出设备；选择具体设备时捕获的是该设备的播放内容。
- 当前版本未实现暂停、热键与系统托盘控制。

## 依赖与许可

- 本项目采用 [MIT License](LICENSE)。
- 内置的 Dear ImGui 采用 MIT License，见 `third_party/imgui/LICENSE.txt`。
- 源码仓库不包含 ffmpeg 二进制；`publish.bat` 生成的 `dist/` 会从本机已安装的 ffmpeg 复制二进制，其许可证随包附带。

## 贡献

Issues 与 Pull Requests 欢迎。提交前请确保 Release 构建通过，并保持源码分层结构。
