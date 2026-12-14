#include "Graphics/Texture.h"
#include "Graphics/GraphicsLog.h"
#include <wincodec.h>
#include <vector>
#pragma comment(lib, "windowscodecs.lib")

using Microsoft::WRL::ComPtr;

namespace
{
    bool LoadFailed(const char* step, HRESULT result, const std::wstring& path)
    {
        LogFailure(step, result);
        fwprintf(stderr, L"[Graphics]   while loading texture: %ls\n", path.c_str());
        return false;
    }
}

bool Texture::Load(ID3D11Device* device, const std::wstring& path)
{
    Reset();

    // 1. PNG file -> RGBA pixel array (WIC)
    ComPtr<IWICImagingFactory> factory;
    HRESULT result = CoCreateInstance(
        CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(factory.GetAddressOf()));
    if (FAILED(result))
    {
        return LoadFailed("CoCreateInstance (WIC factory)", result, path);
    }

    ComPtr<IWICBitmapDecoder> decoder;
    result = factory->CreateDecoderFromFilename(
        path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
        decoder.GetAddressOf());
    if (FAILED(result))
    {
        return LoadFailed("IWICImagingFactory::CreateDecoderFromFilename", result, path);
    }

    ComPtr<IWICBitmapFrameDecode> frame;
    result = decoder->GetFrame(0, frame.GetAddressOf());
    if (FAILED(result))
    {
        return LoadFailed("IWICBitmapDecoder::GetFrame", result, path);
    }

    // PNGs can be stored in many pixel formats; convert all of them to 8-bit RGBA.
    ComPtr<IWICFormatConverter> converter;
    result = factory->CreateFormatConverter(converter.GetAddressOf());
    if (FAILED(result))
    {
        return LoadFailed("IWICImagingFactory::CreateFormatConverter", result, path);
    }

    result = converter->Initialize(
        frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
        nullptr, 0.0, WICBitmapPaletteTypeCustom);
    if (FAILED(result))
    {
        return LoadFailed("IWICFormatConverter::Initialize", result, path);
    }

    UINT imageWidth = 0;
    UINT imageHeight = 0;
    result = converter->GetSize(&imageWidth, &imageHeight);
    if (FAILED(result))
    {
        return LoadFailed("IWICFormatConverter::GetSize", result, path);
    }

    const UINT rowPitch = imageWidth * 4;
    std::vector<BYTE> pixels(static_cast<size_t>(rowPitch) * imageHeight);
    result = converter->CopyPixels(
        nullptr, rowPitch, static_cast<UINT>(pixels.size()), pixels.data());
    if (FAILED(result))
    {
        return LoadFailed("IWICFormatConverter::CopyPixels", result, path);
    }

    return LoadRGBA(device, imageWidth, imageHeight, pixels.data(), path);
}

bool Texture::LoadRGBA(ID3D11Device* device, UINT imageWidth, UINT imageHeight,
                       const BYTE* pixels, const std::wstring& path)
{
    Reset();
    HRESULT result;
    D3D11_TEXTURE2D_DESC textureDesc{};
    textureDesc.Width = imageWidth;
    textureDesc.Height = imageHeight;
    textureDesc.MipLevels = 1;
    textureDesc.ArraySize = 1;
    textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    textureDesc.SampleDesc.Count = 1;
    textureDesc.Usage = D3D11_USAGE_IMMUTABLE;
    textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA textureData{};
    textureData.pSysMem = pixels;
    textureData.SysMemPitch = imageWidth * 4;

    ComPtr<ID3D11Texture2D> texture;
    result = device->CreateTexture2D(&textureDesc, &textureData, texture.GetAddressOf());
    if (FAILED(result))
    {
        return LoadFailed("CreateTexture2D", result, path);
    }

    // 3. Texture -> view that shaders can read
    result = device->CreateShaderResourceView(
        texture.Get(), nullptr, shaderResourceView.ReleaseAndGetAddressOf());
    if (FAILED(result))
    {
        return LoadFailed("CreateShaderResourceView", result, path);
    }

    width = imageWidth;
    height = imageHeight;
    return true;
}

void Texture::Reset()
{
    shaderResourceView.Reset();
    width = 0;
    height = 0;
}
