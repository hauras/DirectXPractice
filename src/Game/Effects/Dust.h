#pragma once
#include <array>
#include <d3d11.h>
#include "Graphics/Texture.h"

class SpriteRenderer;

// 발밑 먼지 (dust.png, 64×64칸 4장: 피어남 → 퍼짐 → 갈라짐 → 점만 남음).
// 달리기 발 디딤, 점프 출발, 착지, 돌진 출발 때 Player가 Spawn을 부른다.
// 띄운 자리에 그대로 남아서 4장을 다 보여 주면 사라진다.
class Dust
{
public:
    Dust() = default;

    Dust(const Dust&) = delete;
    Dust& operator=(const Dust&) = delete;

    bool Initialize(ID3D11Device* device);

    // (x, y)는 먼지 바닥 가운데 (보통 발 위치).
    // 그림은 왼쪽으로 흘러가는 먼지다. flipX면 오른쪽으로 흘러간다.
    void Spawn(float x, float y, bool flipX);

    void Update(float deltaTime);
    void Draw(SpriteRenderer& spriteRenderer) const;

private:
    struct Puff
    {
        bool active = false;
        float x = 0.0f;
        float y = 0.0f;
        bool flipX = false;
        float age = 0.0f;
    };

    Texture texture;
    // 한꺼번에 떠 있을 수 있는 먼지 수. 다 차 있으면 가장 오래된 것을 다시 쓴다.
    std::array<Puff, 12> puffs;
};
