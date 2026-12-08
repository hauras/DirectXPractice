cbuffer SpriteConstants : register(b0)
{
    float2 screenSize;
    float2 spritePosition;
    float2 spriteSize;
    float flipX;
    float padding;
    float2 uvOffset;   // 텍스처에서 읽을 영역의 왼쪽 위 (0~1)
    float2 uvScale;    // 읽을 영역의 크기 (0~1). 시트의 한 프레임만 읽을 때 쓴다
};

Texture2D spriteTexture : register(t0);
SamplerState pointSampler : register(s0);

struct VSOutput
{
    float4 position : SV_POSITION;
    float2 uv       : TEXCOORD0;
};

VSOutput VSMain(float2 position : POSITION)
{
    float2 pixel = spritePosition + position * spriteSize;
    float2 ndc = float2(pixel.x / screenSize.x * 2.0f - 1.0f,
                        1.0f - pixel.y / screenSize.y * 2.0f);

    VSOutput output;
    output.position = float4(ndc, 0.0f, 1.0f);
    // 사각형 안에서의 위치(0~1). 뒤집기는 프레임 안에서만 일어나야 하므로 먼저 적용한다.
    float2 localUv = position;
    if (flipX > 0.5f)
    {
        localUv.x = 1.0f - localUv.x;
    }
    // 시트 전체 중 이번 프레임 영역으로 옮긴다.
    output.uv = uvOffset + localUv * uvScale;
    return output;
}

float4 PSMain(VSOutput input) : SV_TARGET
{
    return spriteTexture.Sample(pointSampler, input.uv);
}
