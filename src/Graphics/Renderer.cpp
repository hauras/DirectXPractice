#include "Graphics/Renderer.h"
#include <algorithm>
#include <cmath>
#include "Graphics/GraphicsLog.h"
#pragma comment(lib, "d3d11.lib")

using Microsoft::WRL::ComPtr;

Renderer::~Renderer()
{
    Shutdown();
}

bool Renderer::Initialize(HWND hwnd)
{
    if (!CreateDevice() || !CreateSwapChain(hwnd) || !CreateRenderTarget())
    {
        Shutdown();
        return false;
    }
    return true;
}

bool Renderer::CreateDevice()
{
    UINT flags = 0;
#if defined(_DEBUG)
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    const D3D_FEATURE_LEVEL featureLevels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
    };

    HRESULT result = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        featureLevels, _countof(featureLevels), D3D11_SDK_VERSION,
        device.ReleaseAndGetAddressOf(), nullptr, context.ReleaseAndGetAddressOf());

#if defined(_DEBUG)
    if (result == DXGI_ERROR_SDK_COMPONENT_MISSING)
    {
        fputs("[Graphics] D3D debug layer is not installed. "
              "Install 'Graphics Tools' in Windows optional features to enable it.\n",
              stderr);
        flags &= ~D3D11_CREATE_DEVICE_DEBUG;
        result = D3D11CreateDevice(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
            featureLevels, _countof(featureLevels), D3D11_SDK_VERSION,
            device.ReleaseAndGetAddressOf(), nullptr, context.ReleaseAndGetAddressOf());
    }
#endif

    if (FAILED(result))
    {
        LogFailure("D3D11CreateDevice", result);
        return false;
    }
    return true;
}

bool Renderer::CreateSwapChain(HWND hwnd)
{
    ComPtr<IDXGIDevice> dxgiDevice;
    HRESULT result = device.As(&dxgiDevice);
    if (FAILED(result))
    {
        LogFailure("Query IDXGIDevice", result);
        return false;
    }

    ComPtr<IDXGIAdapter> adapter;
    result = dxgiDevice->GetAdapter(adapter.GetAddressOf());
    if (FAILED(result))
    {
        LogFailure("IDXGIDevice::GetAdapter", result);
        return false;
    }

    ComPtr<IDXGIFactory2> factory;
    result = adapter->GetParent(IID_PPV_ARGS(factory.GetAddressOf()));
    if (FAILED(result))
    {
        LogFailure("IDXGIAdapter::GetParent", result);
        return false;
    }

    DXGI_SWAP_CHAIN_DESC1 swapChainDesc{};
    swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapChainDesc.SampleDesc.Count = 1;
    swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc.BufferCount = 2;
    swapChainDesc.Scaling = DXGI_SCALING_STRETCH;
    swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    result = factory->CreateSwapChainForHwnd(
        device.Get(), hwnd, &swapChainDesc, nullptr, nullptr,
        swapChain.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreateSwapChainForHwnd", result);
        return false;
    }

    factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);

    result = swapChain->GetDesc1(&swapChainDesc);
    if (FAILED(result))
    {
        LogFailure("IDXGISwapChain1::GetDesc1", result);
        return false;
    }
    backBufferWidth = swapChainDesc.Width;
    backBufferHeight = swapChainDesc.Height;
    return true;
}

bool Renderer::CreateRenderTarget()
{
    ComPtr<ID3D11Texture2D> backBuffer;
    HRESULT result = swapChain->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf()));
    if (FAILED(result))
    {
        LogFailure("IDXGISwapChain::GetBuffer", result);
        return false;
    }

    result = device->CreateRenderTargetView(
        backBuffer.Get(), nullptr, renderTargetView.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreateRenderTargetView", result);
        return false;
    }
    return true;
}

void Renderer::Resize(UINT width, UINT height)
{
    if (!swapChain || width == 0 || height == 0)
    {
        return;
    }
    if (width == backBufferWidth && height == backBufferHeight)
    {
        return;
    }

    context->OMSetRenderTargets(0, nullptr, nullptr);
    renderTargetView.Reset();
    context->Flush();

    const HRESULT result = swapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(result))
    {
        LogFailure("IDXGISwapChain::ResizeBuffers", result);
        return;
    }

    backBufferWidth = width;
    backBufferHeight = height;
    CreateRenderTarget();
}

bool Renderer::BeginFrame()
{
    if (!renderTargetView)
    {
        fputs("[Graphics] BeginFrame called without a render target.\n", stderr);
        return false;
    }

    ID3D11RenderTargetView* const renderTargets[] = {renderTargetView.Get()};
    context->OMSetRenderTargets(1, renderTargets, nullptr);

    // 창 전체를 검게 지운다 (게임 화면 바깥 띠). 게임은 아래 뷰포트 안에만 그려진다.
    const float clearColor[] = {0.0f, 0.0f, 0.0f, 1.0f};
    context->ClearRenderTargetView(renderTargetView.Get(), clearColor);

    // 뷰포트 = 게임 화면이 들어갈 자리. 게임은 gameWidth×gameHeight 좌표로 그리고,
    // GPU가 이 사각형 크기로 늘려 준다 (1920×1080이면 1.5배).
    float left = 0.0f;
    float top = 0.0f;
    float scale = 1.0f;
    GetGameViewport(left, top, scale);
    D3D11_VIEWPORT viewport{};
    viewport.TopLeftX = left;
    viewport.TopLeftY = top;
    viewport.Width = gameWidth * scale;
    viewport.Height = gameHeight * scale;
    viewport.MaxDepth = 1.0f;
    context->RSSetViewports(1, &viewport);
    return true;
}

void Renderer::GetGameViewport(float& left, float& top, float& scale) const
{
    const float windowWidth = static_cast<float>(backBufferWidth);
    const float windowHeight = static_cast<float>(backBufferHeight);
    // 가로·세로 중 덜 늘어나는 쪽에 맞춘다 (비율 유지). 띠가 반씩 나뉘게 가운데에 둔다.
    scale = std::min(windowWidth / gameWidth, windowHeight / gameHeight);
    // 정수 배에 아주 가까우면 정수로 맞춘다 (픽셀이 고르게 커지도록)
    const float rounded = std::round(scale);
    if (rounded >= 1.0f && std::fabs(scale - rounded) < 0.01f)
    {
        scale = rounded;
    }
    left = std::floor((windowWidth - gameWidth * scale) * 0.5f);
    top = std::floor((windowHeight - gameHeight * scale) * 0.5f);
}

void Renderer::WindowToGame(float windowX, float windowY, float& gameX, float& gameY) const
{
    float left = 0.0f;
    float top = 0.0f;
    float scale = 1.0f;
    GetGameViewport(left, top, scale);
    gameX = (windowX - left) / scale;
    gameY = (windowY - top) / scale;
}

bool Renderer::EndFrame()
{
    const HRESULT result = swapChain->Present(1, 0);
    if (FAILED(result))
    {
        if (result == DXGI_ERROR_DEVICE_REMOVED || result == DXGI_ERROR_DEVICE_RESET)
        {
            LogFailure("Present (device removed reason)", device->GetDeviceRemovedReason());
        }
        LogFailure("IDXGISwapChain::Present", result);
        return false;
    }
    return true;
}

void Renderer::Shutdown()
{
    if (context)
    {
        context->ClearState();
        context->Flush();
    }

    renderTargetView.Reset();
    swapChain.Reset();
    context.Reset();
    device.Reset();

    backBufferWidth = 0;
    backBufferHeight = 0;
}
