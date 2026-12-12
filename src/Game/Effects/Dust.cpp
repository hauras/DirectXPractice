#include "Game/Effects/Dust.h"

#include <cmath>
#include <cstdio>
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    constexpr float CellSize = 64.0f;
    constexpr int FrameCount = 4;
    // 칸마다 보여 주는 시간: 피어남 → 퍼짐 → 갈라짐 → 점만 남음
    constexpr float FrameTimes[FrameCount] = {0.05f, 0.06f, 0.06f, 0.06f};
    constexpr float Life = FrameTimes[0] + FrameTimes[1] + FrameTimes[2] + FrameTimes[3];
    // 칸 안의 기준점: 가장 크게 퍼진 2번 칸의 가로 가운데, 먼지 바닥 줄.
    constexpr float PivotX = 32.0f;
    constexpr float PivotY = 56.0f;
}

bool Dust::Initialize(ID3D11Device* device)
{
    if (!texture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\dust.png"))
    {
        fprintf(stderr, "[Dust] Failed to load dust.png.\n");
        return false;
    }
    return true;
}

void Dust::Spawn(float x, float y, bool flipX)
{
    // 빈 자리를 찾고, 없으면 가장 오래된 먼지를 덮어쓴다.
    Puff* slot = &puffs[0];
    for (Puff& puff : puffs)
    {
        if (!puff.active)
        {
            slot = &puff;
            break;
        }
        if (puff.age > slot->age)
        {
            slot = &puff;
        }
    }
    slot->active = true;
    slot->x = x;
    slot->y = y;
    slot->flipX = flipX;
    slot->age = 0.0f;
}

void Dust::Update(float deltaTime)
{
    for (Puff& puff : puffs)
    {
        if (!puff.active)
        {
            continue;
        }
        puff.age += deltaTime;
        if (puff.age >= Life)
        {
            puff.active = false;
        }
    }
}

void Dust::Draw(SpriteRenderer& spriteRenderer) const
{
    const float frameWidth = 1.0f / static_cast<float>(FrameCount);
    for (const Puff& puff : puffs)
    {
        if (!puff.active)
        {
            continue;
        }

        // 지난 시간으로 칸을 고른다.
        int frame = 0;
        float time = puff.age;
        while (frame < FrameCount - 1 && time >= FrameTimes[frame])
        {
            time -= FrameTimes[frame];
            ++frame;
        }

        // 뒤집으면 기준점도 칸 반대편으로 간다.
        const float pivotX = puff.flipX ? CellSize - PivotX : PivotX;
        const UvRect uv{static_cast<float>(frame) * frameWidth, 0.0f, frameWidth, 1.0f};
        spriteRenderer.Draw(texture, std::round(puff.x - pivotX), std::round(puff.y - PivotY),
                            CellSize, CellSize, puff.flipX, uv);
    }
}
