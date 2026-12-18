#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include <string>

// A 2D image on the GPU, loaded from a PNG file with WIC.
// Requires CoInitializeEx to have been called on this thread.
class Texture
{
public:
    Texture() = default;

    Texture(Texture&&) noexcept = default;
    Texture& operator=(Texture&&) noexcept = default;
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    bool Load(ID3D11Device* device, const std::wstring& path);
    bool LoadRGBA(ID3D11Device* device, UINT w, UINT h, const BYTE* pixels,
                  const std::wstring& label = L"generated texture");
    void Reset();

    ID3D11ShaderResourceView* GetShaderResourceView() const { return shaderResourceView.Get(); }
    UINT GetWidth() const { return width; }
    UINT GetHeight() const { return height; }

private:
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shaderResourceView;
    UINT width = 0;
    UINT height = 0;
};
