cmake_minimum_required(VERSION 3.20)
project(ScreenRecorder VERSION 1.0.0 LANGUAGES CXX)

# 静态链接 CRT（/MT），分发时无需目标机器安装 VC++ Redistributable。
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8 /W3)
endif()

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")

add_executable(ScreenRecorder WIN32
    src/main.cpp
    src/common/LogSink.cpp
    src/common/StringUtil.cpp
    src/audio/AudioDevice.cpp
    src/audio/AudioMixer.cpp
    src/audio/WasapiCapture.cpp
    src/capture/MonitorEnumerator.cpp
    src/capture/RegionSelector.cpp
    src/capture/WindowEnumerator.cpp
    src/ffmpeg/CommandBuilder.cpp
    src/recorder/Recorder.cpp
    src/platform/RenderWindow.cpp
    src/app/AppState.cpp
    src/app/Theme.cpp
    src/app/Ui.cpp
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)

target_include_directories(ScreenRecorder PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends"
)

target_link_libraries(ScreenRecorder PRIVATE
    d3d11.lib
    dxgi.lib
    dwmapi.lib
    comdlg32.lib
    ole32.lib
    propsys.lib
    winmm.lib
)
