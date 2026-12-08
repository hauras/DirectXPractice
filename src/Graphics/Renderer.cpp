#include "Graphics/Renderer.h"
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

    D3D11_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(backBufferWidth);
    viewport.Height = static_cast<float>(backBufferHeight);
    viewport.MaxDepth = 1.0f;
    context->RSSetViewports(1, &viewport);

    const float clearColor[] = {0.12f, 0.05f, 0.20f, 1.0f};
    context->ClearRenderTargetView(renderTargetView.Get(), clearColor);
    return true;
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
