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

// 그림에 덧입힐 색과 투명도. 기본값은 그림 그대로다.
// 잔상(단색 실루엣)이나 서서히 사라지는 이펙트에 쓴다.
enum class Cue { None, Glint, Claws, Sight, Pool, Brush, Direction, Ember, Blade, TitleInk, FoxTail };
struct SpriteTint
{
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float fill = 0.0f;     // 0이면 원래 색, 1이면 (r, g, b) 단색
    float opacity = 1.0f;  // 1이면 그대로, 0이면 안 보임
    float enemyRim = 0.0f;
    Cue cue = Cue::None;
    float progress = 0;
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
              bool flipX = false, const UvRect& uv = UvRect{}, float rotation = 0.0f,
              const SpriteTint& tint = SpriteTint{});
    void End();

    // true면 이후 Draw가 "더하기"로 그려진다: 밑의 색에 그림 색을 더해서 겹칠수록 밝아진다.
    // 빛·불꽃 이펙트용. 다 그렸으면 false로 돌려 놓는다. Begin은 항상 false(보통 그리기)로 시작한다.
    void SetAdditive(bool additive);

    // true면 이후 Draw가 이웃 텍셀을 섞어서(선형 필터) 그린다. 그림을 정수 배가 아닌 크기(예: 0.65배)로
    // 줄일 때 쓴다: 점 필터로 줄이면 몇 줄마다 한 줄씩 빠져서 들쭉날쭉해진다.
    // 다 그렸으면 false로 돌려 놓는다. Begin은 항상 false(점 필터)로 시작한다.
    void SetSmooth(bool smooth);
    void SetZoom(float value) { zoom = value; }

    // 모든 Draw 위치에 더할 값. 화면 흔들림에 쓴다.
    void SetCameraOffset(float x, float y)
    {
        cameraOffsetX = x;
        cameraOffsetY = y;
    }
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
    ComPtr<ID3D11SamplerState> linearSampler;  // SetSmooth(true)일 때
    ComPtr<ID3D11BlendState> alphaBlend;
    ComPtr<ID3D11BlendState> additiveBlend;

    // Valid only between Begin() and End(). Not owned.
    ID3D11DeviceContext* context = nullptr;
    // 한 Begin/End 구간에서만 유효하다. 실제 바인딩은 보이는 그림을 그릴 때 한다.
    ID3D11ShaderResourceView* boundView = nullptr;
    bool hasView = false;
    bool wantSmooth = false, boundSmooth = false;
    bool wantAdditive = false, boundAdditive = false;
    float screenWidth = 0.0f;
    float screenHeight = 0.0f;
    float cameraOffsetX = 0.0f;
    float zoom = 1.f;
    float cameraOffsetY = 0.0f;
};
