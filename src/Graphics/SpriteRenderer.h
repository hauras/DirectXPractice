#pragma once
#include <d3d11.h>
#include <wrl/client.h>

class Texture;

// 텍스처에서 읽을 영역. 0~1 비율이며 기본값은 그림 전체다.
// 스프라이트 시트에서 한 프레임만 그릴 때 쓴다.
struct UvRect
{
    float u = 0.0f;
    float v = 0.0f;
    float width = 1.0f;
    float height = 1.0f;
};

class SpriteRenderer
{
public:
    SpriteRenderer() = default;
    ~SpriteRenderer();

    SpriteRenderer(const SpriteRenderer&) = delete;
    SpriteRenderer& operator=(const SpriteRenderer&) = delete;

    bool Initialize(ID3D11Device* device);
    void Begin(ID3D11DeviceContext* deviceContext, float screenWidth, float screenHeight);
    void Draw(const Texture& texture, float x, float y, float width, float height,
              bool flipX = false, const UvRect& uv = UvRect{}, float rotation = 0.0f);
    void End();
    void Shutdown();

private:
    template <typename T>
    using ComPtr = Microsoft::WRL::ComPtr<T>;

    bool CreateBuffers(ID3D11Device* device);
    bool CreateShaders(ID3D11Device* device);
    bool CreateStates(ID3D11Device* device);

    ComPtr<ID3D11Buffer> vertexBuffer;
    ComPtr<ID3D11Buffer> constantBuffer;
    ComPtr<ID3D11VertexShader> vertexShader;
    ComPtr<ID3D11InputLayout> inputLayout;
    ComPtr<ID3D11PixelShader> pixelShader;
    ComPtr<ID3D11SamplerState> pointSampler;
    ComPtr<ID3D11BlendState> alphaBlend;

    // Valid only between Begin() and End(). Not owned.
    ID3D11DeviceContext* context = nullptr;
    float screenWidth = 0.0f;
    float screenHeight = 0.0f;
};
