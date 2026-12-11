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

    // 게임 화면 크기 (고정). 창이 몇 픽셀이든 게임은 이 크기로 그리고, 창 안에서 비율을 지켜
    // 가장 크게 들어가게 키운다. 남는 곳(위아래 또는 양옆)은 검은 띠.
    void SetGameSize(float width, float height)
    {
        gameWidth = width;
        gameHeight = height;
    }
    // 창 좌표(마우스) → 게임 화면 좌표. 검은 띠를 빼고 배율로 나눈다.
    void WindowToGame(float windowX, float windowY, float& gameX, float& gameY) const;

private:
    template <typename T>
    using ComPtr = Microsoft::WRL::ComPtr<T>;

    bool CreateDevice();
    bool CreateSwapChain(HWND hwnd);
    bool CreateRenderTarget();
    // 지금 창 크기에서 게임 화면이 들어갈 자리 (왼쪽 위, 배율)
    void GetGameViewport(float& left, float& top, float& scale) const;

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain1> swapChain;
    ComPtr<ID3D11RenderTargetView> renderTargetView;

    UINT backBufferWidth = 0;
    UINT backBufferHeight = 0;
    float gameWidth = 1280.0f;
    float gameHeight = 720.0f;
};
