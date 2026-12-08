cbuffer SpriteConstants : register(b0)
{
    float2 screenSize;
    float2 spritePosition;
    float2 spriteSize;
    float flipX;
    float rotation;    // 사각형 가운데를 축으로 돌리는 각도 (라디안, 화면에서 시계 방향이 +)
    float2 uvOffset;   // 텍스처에서 읽을 영역의 왼쪽 위 (0~1)
    float2 uvScale;    // 읽을 영역의 크기 (0~1). 시트의 한 프레임만 읽을 때 쓴다
    float4 fillColor;  // rgb: 덮어 칠할 색, a: 얼마나 덮을지 (0이면 원래 색, 1이면 단색 실루엣)
    float opacity;     // 전체 투명도 (1이면 그대로, 0이면 안 보임)
    float3 padding;    // cbuffer는 16바이트 단위라 채워 둔다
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
    // 가운데를 (0, 0)으로 옮긴 뒤 회전하고 다시 제자리로 돌린다.
    // 화면 y가 아래로 커지므로, 이 식은 화면에서 시계 방향으로 돈다.
    float2 halfSize = spriteSize * 0.5f;
    float2 local = position * spriteSize - halfSize;
    float s = sin(rotation);
    float c = cos(rotation);
    float2 rotated = float2(local.x * c - local.y * s,
                            local.x * s + local.y * c);
    float2 pixel = spritePosition + halfSize + rotated;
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
    float4 color = spriteTexture.Sample(pointSampler, input.uv);
    // 잔상처럼 그림 모양은 그대로 두고 색만 한 가지로 칠할 때 쓴다.
    color.rgb = lerp(color.rgb, fillColor.rgb, fillColor.a);
    color.a *= opacity;
    return color;
}
