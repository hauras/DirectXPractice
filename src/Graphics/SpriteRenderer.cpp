#include "Graphics/SpriteRenderer.h"
#include "Graphics/GraphicsLog.h"
#include "Core/Paths.h"
#include "Graphics/Texture.h"
#include <d3dcompiler.h>
#include <string>
#pragma comment(lib, "d3dcompiler.lib")

using Microsoft::WRL::ComPtr;

namespace
{
    struct Vertex
    {
        float x;
        float y;
    };

    // shaders/Quad.hlsl의 cbuffer SpriteConstants와 순서·크기가 같아야 한다.
    struct SpriteConstants
    {
        float screenWidth;
        float screenHeight;
        float positionX;
        float positionY;
        float sizeX;
        float sizeY;
        float flipX;
        float rotation;  // 라디안, 화면에서 시계 방향이 +
        float uvOffsetX;   // 텍스처에서 읽을 영역의 왼쪽 위 (0~1)
        float uvOffsetY;
        float uvScaleX;    // 읽을 영역의 크기 (0~1)
        float uvScaleY;
        float fillR;       // 덮어 칠할 색
        float fillG;
        float fillB;
        float fillAmount;  // 0~1
        float opacity;
        float enemyRim;
        float cue, progress;
    };
    static_assert(sizeof(SpriteConstants) % 16 == 0,
                  "Constant buffer size must be a multiple of 16 bytes");

    HRESULT CompileShader(const std::wstring& path, const char* entryPoint,
                          const char* profile, ComPtr<ID3DBlob>& bytecode)
    {
        UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
#if defined(_DEBUG)
        flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

        ComPtr<ID3DBlob> errors;
        const HRESULT result = D3DCompileFromFile(
            path.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, entryPoint,
            profile, flags, 0, bytecode.ReleaseAndGetAddressOf(),
            errors.GetAddressOf());

        if (errors)
        {
            const char* text = static_cast<const char*>(errors->GetBufferPointer());
            fputs(text, stderr);
            OutputDebugStringA(text);
        }
        if (FAILED(result))
        {
            fwprintf(stderr, L"[Graphics] Shader compile failed: %ls (%hs, %hs)\n",
                     path.c_str(), entryPoint, profile);
        }
        return result;
    }
}

SpriteRenderer::~SpriteRenderer()
{
    Shutdown();
}

bool SpriteRenderer::Initialize(ID3D11Device* device)
{
    if (!CreateBuffers(device) || !CreateShaders(device) || !CreateStates(device))
    {
        Shutdown();
        return false;
    }
    return true;
}

bool SpriteRenderer::CreateBuffers(ID3D11Device* device)
{
    // Unit square (0..1). The vertex shader scales it to the sprite's pixel rect.
    const Vertex vertices[] = {
        {0.0f, 0.0f},
        {1.0f, 0.0f},
        {0.0f, 1.0f},

        {1.0f, 0.0f},
        {1.0f, 1.0f},
        {0.0f, 1.0f},
    };

    D3D11_BUFFER_DESC vertexBufferDesc{};
    vertexBufferDesc.ByteWidth = sizeof(vertices);
    vertexBufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
    vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA vertexData{};
    vertexData.pSysMem = vertices;

    HRESULT result = device->CreateBuffer(
        &vertexBufferDesc, &vertexData, vertexBuffer.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreateBuffer (quad vertices)", result);
        return false;
    }

    D3D11_BUFFER_DESC constantBufferDesc{};
    constantBufferDesc.ByteWidth = sizeof(SpriteConstants);
    constantBufferDesc.Usage = D3D11_USAGE_DEFAULT;
    constantBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

    result = device->CreateBuffer(
        &constantBufferDesc, nullptr, constantBuffer.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreateBuffer (sprite constants)", result);
        return false;
    }
    return true;
}

bool SpriteRenderer::CreateShaders(ID3D11Device* device)
{
    const std::wstring executableDirectory = GetExecutableDirectory();
    if (executableDirectory.empty())
    {
        LogFailure("GetModuleFileNameW", HRESULT_FROM_WIN32(GetLastError()));
        return false;
    }
    const std::wstring shaderPath = executableDirectory + L"shaders\\Quad.hlsl";

    ComPtr<ID3DBlob> vertexBytecode;
    HRESULT result = CompileShader(shaderPath, "VSMain", "vs_5_0", vertexBytecode);
    if (FAILED(result))
    {
        LogFailure("Compile vertex shader", result);
        return false;
    }

    result = device->CreateVertexShader(
        vertexBytecode->GetBufferPointer(), vertexBytecode->GetBufferSize(),
        nullptr, vertexShader.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreateVertexShader", result);
        return false;
    }

    const D3D11_INPUT_ELEMENT_DESC inputElements[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };

    result = device->CreateInputLayout(
        inputElements, _countof(inputElements),
        vertexBytecode->GetBufferPointer(), vertexBytecode->GetBufferSize(),
        inputLayout.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreateInputLayout", result);
        return false;
    }

    ComPtr<ID3DBlob> pixelBytecode;
    result = CompileShader(shaderPath, "PSMain", "ps_5_0", pixelBytecode);
    if (FAILED(result))
    {
        LogFailure("Compile pixel shader", result);
        return false;
    }

    result = device->CreatePixelShader(
        pixelBytecode->GetBufferPointer(), pixelBytecode->GetBufferSize(),
        nullptr, pixelShader.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreatePixelShader", result);
        return false;
    }
    return true;
}

bool SpriteRenderer::CreateStates(ID3D11Device* device)
{
    // Point sampling keeps pixel art crisp (no blur between texels).
    D3D11_SAMPLER_DESC samplerDesc{};
    samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

    HRESULT result = device->CreateSamplerState(
        &samplerDesc, pointSampler.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreateSamplerState (point)", result);
        return false;
    }

    // 정수 배가 아닌 크기로 줄여 그리는 캐릭터용 (SetSmooth)
    samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    result = device->CreateSamplerState(&samplerDesc, linearSampler.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreateSamplerState (linear)", result);
        return false;
    }

    // Standard alpha blending: final = src * srcAlpha + dest * (1 - srcAlpha).
    D3D11_BLEND_DESC blendDesc{};
    D3D11_RENDER_TARGET_BLEND_DESC& target = blendDesc.RenderTarget[0];
    target.BlendEnable = TRUE;
    target.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    target.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    target.BlendOp = D3D11_BLEND_OP_ADD;
    target.SrcBlendAlpha = D3D11_BLEND_ONE;
    target.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

    result = device->CreateBlendState(&blendDesc, alphaBlend.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreateBlendState (alpha)", result);
        return false;
    }

    // 더하기 블렌딩: final = src * srcAlpha + dest. 밑 색을 지우지 않고 빛을 더한다.
    target.DestBlend = D3D11_BLEND_ONE;
    target.DestBlendAlpha = D3D11_BLEND_ONE;
    result = device->CreateBlendState(&blendDesc, additiveBlend.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        LogFailure("CreateBlendState (additive)", result);
        return false;
    }
    return true;
}

void SpriteRenderer::SetAdditive(bool additive)
{
    wantAdditive = additive;
}

void SpriteRenderer::SetSmooth(bool smooth)
{
    wantSmooth = smooth;
}

void SpriteRenderer::Begin(ID3D11DeviceContext* deviceContext, float width, float height)
{
    context = deviceContext;
    hasView = false;
    wantSmooth = boundSmooth = false;
    wantAdditive = boundAdditive = false;
    screenWidth = width;
    screenHeight = height;

    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    context->IASetInputLayout(inputLayout.Get());
    context->IASetVertexBuffers(0, 1, vertexBuffer.GetAddressOf(), &stride, &offset);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(vertexShader.Get(), nullptr, 0);
    context->VSSetConstantBuffers(0, 1, constantBuffer.GetAddressOf());
    context->PSSetShader(pixelShader.Get(), nullptr, 0);
    // 픽셀 셰이더도 색·투명도(fillColor, opacity)를 읽으므로 같은 상수 버퍼를 묶는다.
    context->PSSetConstantBuffers(0, 1, constantBuffer.GetAddressOf());
    context->PSSetSamplers(0, 1, pointSampler.GetAddressOf());
    context->OMSetBlendState(alphaBlend.Get(), nullptr, 0xFFFFFFFF);
}

void SpriteRenderer::Draw(const Texture& texture, float x, float y, float width, float height,
                          bool flipX, const UvRect& uv, float rotation,
                          const SpriteTint& tint)
{
    if (!context)
    {
        fputs("[Graphics] SpriteRenderer::Draw called outside Begin/End.\n", stderr);
        return;
    }

    const float left = (x + cameraOffsetX)*zoom + screenWidth*(1-zoom)*.5f;
    const float top = (y + cameraOffsetY)*zoom + screenHeight*(1-zoom)*.62f;
    const float w = width*zoom, h = height*zoom;
    // 회전한 사각형은 꼭짓점이 화면 안으로 들어올 수 있으므로 제외하지 않는다.
    if (rotation == 0.f && w >= 0 && h >= 0 &&
        (left >= screenWidth || top >= screenHeight || left+w <= 0 || top+h <= 0))
        return;

    if (wantSmooth != boundSmooth)
    {
        context->PSSetSamplers(0, 1, wantSmooth ? linearSampler.GetAddressOf() : pointSampler.GetAddressOf());
        boundSmooth = wantSmooth;
    }
    if (wantAdditive != boundAdditive)
    {
        context->OMSetBlendState(wantAdditive ? additiveBlend.Get() : alphaBlend.Get(), nullptr, 0xFFFFFFFF);
        boundAdditive = wantAdditive;
    }
    auto* view = texture.GetShaderResourceView();
    if (!hasView || view != boundView)
    {
        context->PSSetShaderResources(0, 1, &view);
        boundView = view;
        hasView = true;
    }

    const SpriteConstants constants = {
        screenWidth, screenHeight,
        left, top, w, h,
        flipX ? 1.0f : 0.0f, rotation,
        uv.u, uv.v,
        uv.width, uv.height,
        tint.r, tint.g, tint.b, tint.fill,
        tint.opacity,
        tint.enemyRim,
        static_cast<float>(tint.cue), tint.progress,
    };
    context->UpdateSubresource(constantBuffer.Get(), 0, nullptr, &constants, 0, 0);
    context->Draw(6, 0);
}

void SpriteRenderer::End()
{
    context = nullptr;
}

void SpriteRenderer::Shutdown()
{
    context = nullptr;
    alphaBlend.Reset();
    additiveBlend.Reset();
    pointSampler.Reset();
    linearSampler.Reset();
    pixelShader.Reset();
    inputLayout.Reset();
    vertexShader.Reset();
    constantBuffer.Reset();
    vertexBuffer.Reset();
}
