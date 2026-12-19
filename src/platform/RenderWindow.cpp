#include "RenderWindow.h"

#include <imgui.h>
#include <backends/imgui_impl_win32.h>
#include <backends/imgui_impl_dx11.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {
const wchar_t* const kWindowClass = L"ScreenRecorderWindowClass";
}

RenderWindow* RenderWindow::s_instance = nullptr;

RenderWindow& RenderWindow::Instance()
{
    static RenderWindow window;
    return window;
}

bool RenderWindow::CreateRenderTarget()
{
    ID3D11Texture2D* backBuffer = nullptr;
    if (FAILED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))))
        return false;
    HRESULT hr = device->CreateRenderTargetView(backBuffer, nullptr, &renderTarget);
    backBuffer->Release();
    return SUCCEEDED(hr);
}

void RenderWindow::CleanupRenderTarget()
{
    if (renderTarget) { renderTarget->Release(); renderTarget = nullptr; }
}

bool RenderWindow::InitDevice()
{
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        levels, 2, D3D11_SDK_VERSION, &sd, &swapChain, &device, nullptr, &context);
    if (FAILED(hr))
    {
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            levels, 2, D3D11_SDK_VERSION, &sd, &swapChain, &device, nullptr, &context);
    }
    if (FAILED(hr)) return false;
    return CreateRenderTarget();
}

void RenderWindow::CleanupDevice()
{
    CleanupRenderTarget();
    if (swapChain) { swapChain->Release(); swapChain = nullptr; }
    if (context) { context->Release(); context = nullptr; }
    if (device) { device->Release(); device = nullptr; }
}

LRESULT CALLBACK RenderWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam))
        return true;

    auto* self = s_instance;
    switch (msg)
    {
    case WM_GETMINMAXINFO:
    {
        // 限制最小尺寸，避免窗口缩小时后控件互相挤压。
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
        mmi->ptMinTrackSize.x = 900;
        mmi->ptMinTrackSize.y = 560;
        return 0;
    }
    case WM_SIZE:
        if (self && self->device && wParam != SIZE_MINIMIZED)
        {
            self->resizeWidth = static_cast<UINT>(LOWORD(lParam));
            self->resizeHeight = static_cast<UINT>(HIWORD(lParam));
        }
        if (self) self->swapChainOccluded = false;
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

bool RenderWindow::Create(HINSTANCE hInstance, int nCmdShow,
    const wchar_t* title, int width, int height)
{
    instance = hInstance;
    s_instance = this;

    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, hInstance,
                       nullptr, nullptr, nullptr, nullptr, kWindowClass, nullptr };
    windowClass = RegisterClassExW(&wc);
    if (!windowClass) return false;

    hwnd = CreateWindowW(kWindowClass, title, WS_OVERLAPPEDWINDOW,
        80, 60, width, height, nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) return false;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    return true;
}

void RenderWindow::Shutdown()
{
    CleanupDevice();
    if (hwnd) { DestroyWindow(hwnd); hwnd = nullptr; }
    if (windowClass) { UnregisterClassW(kWindowClass, instance); windowClass = 0; }
    s_instance = nullptr;
}

bool RenderWindow::ShouldSkipFrame()
{
    if (swapChainOccluded && swapChain &&
        swapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
    {
        Sleep(10);
        return true;
    }
    swapChainOccluded = false;
    return false;
}

void RenderWindow::ProcessResize()
{
    if (resizeWidth != 0 && resizeHeight != 0 && swapChain)
    {
        CleanupRenderTarget();
        swapChain->ResizeBuffers(0, resizeWidth, resizeHeight, DXGI_FORMAT_UNKNOWN, 0);
        CreateRenderTarget();
        resizeWidth = resizeHeight = 0;
    }
}

void RenderWindow::BeginFrame()
{
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void RenderWindow::EndFrame()
{
    ImGui::Render();

    const float clearColor[4] = { 0.10f, 0.11f, 0.13f, 1.0f };
    context->OMSetRenderTargets(1, &renderTarget, nullptr);
    context->ClearRenderTargetView(renderTarget, clearColor);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    HRESULT hr = swapChain->Present(1, 0);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
    {
        CleanupDevice();
        InitDevice();
    }
}
