#pragma once
#include <Windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

// Owns the D3D11 device and the window's swap chain.
// Each frame: BeginFrame() -> draw with other renderers -> EndFrame().
class Renderer
{
public:
    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool Initialize(HWND hwnd);
    void Resize(UINT width, UINT height);
    bool BeginFrame();
    bool EndFrame();
    void Shutdown();

    ID3D11Device* GetDevice() const { return device.Get(); }
    ID3D11DeviceContext* GetContext() const { return context.Get(); }
    UINT GetBackBufferWidth() const { return backBufferWidth; }
    UINT GetBackBufferHeight() const { return backBufferHeight; }

private:
    template <typename T>
    using ComPtr = Microsoft::WRL::ComPtr<T>;

    bool CreateDevice();
    bool CreateSwapChain(HWND hwnd);
    bool CreateRenderTarget();

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain1> swapChain;
    ComPtr<ID3D11RenderTargetView> renderTargetView;

    UINT backBufferWidth = 0;
    UINT backBufferHeight = 0;
};
