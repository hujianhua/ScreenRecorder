#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

// Win32 窗口 + DirectX 11 交换链，承载 ImGui 渲染。
class RenderWindow
{
public:
    static RenderWindow& Instance();

    bool Create(HINSTANCE hInstance, int nCmdShow, const wchar_t* title, int width, int height);
    bool InitDevice();
    void Shutdown();

    HWND Handle() const { return hwnd; }
    ID3D11Device* Device() const { return device; }
    ID3D11DeviceContext* Context() const { return context; }

    bool ShouldSkipFrame();
    void ProcessResize();
    void BeginFrame();
    void EndFrame();

private:
    RenderWindow() = default;
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    bool CreateRenderTarget();
    void CleanupRenderTarget();
    void CleanupDevice();

    static RenderWindow* s_instance;

    HWND hwnd = nullptr;
    HINSTANCE instance = nullptr;
    ATOM windowClass = 0;

    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    IDXGISwapChain* swapChain = nullptr;
    ID3D11RenderTargetView* renderTarget = nullptr;

    UINT resizeWidth = 0;
    UINT resizeHeight = 0;
    bool swapChainOccluded = false;
};
