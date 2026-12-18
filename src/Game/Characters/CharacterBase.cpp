#include "Game/Characters/CharacterBase.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Paths.h"
#include "Game/World/Level.h"
#include "Graphics/SpriteRenderer.h"
#include "Graphics/Texture.h"

namespace
{
    constexpr float MoveSubstep = 8.0f;      // 한 번에 이보다 많이 움직이면 나눠서 움직인다 (벽 뚫기 방지)
    constexpr float Gravity = 2000.0f;       // 초당 속도 증가량 (픽셀/초²)
    constexpr float MaxFallSpeed = 1200.0f;  // 너무 빨라지지 않게 막는 최대 낙하 속도
    constexpr float MaxStepUp = 34.0f;       // 걸어서 올라서는 턱 높이. 이보다 높으면 뛰어야 한다
}

bool CharacterBase::LoadSprite(Texture& texture, ID3D11Device* device, const wchar_t* fileName)
{
    if (!texture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\" + fileName))
    {
        fprintf(stderr, "[Character] Failed to load %ls.\n", fileName);
        return false;
    }
    return true;
}

void CharacterBase::DrawFrame(SpriteRenderer& spriteRenderer, const SpriteTint& tint, const Texture& texture,
                              const UvRect& uv, float rotation) const
{
    // 픽셀아트가 흔들리지 않게 그리는 위치는 정수 픽셀로 맞춘다.
    const float drawX = std::round(feetX - DrawPivotX);
    const float drawY = std::round(feetY - DrawPivotY);
    spriteRenderer.SetSmooth(true);  // 정수 배가 아닌 크기로 줄여 그리므로
    spriteRenderer.Draw(texture, drawX, drawY, DrawSize, DrawSize, facingLeft, uv, rotation, tint);
    spriteRenderer.SetSmooth(false);
}

CharacterBase::MoveResult CharacterBase::MoveBy(float moveX, float moveY)
{
    MoveResult result;
    if (!level)
    {
        feetX += moveX;
        feetY += moveY;
        return result;
    }

    // 한 번에 크게 움직이면 얇은 벽을 건너뛸 수 있으므로, 작은 걸음으로 나눠서 움직인다.
    const float longest = std::max(std::fabs(moveX), std::fabs(moveY));
    const int steps = std::max(1, static_cast<int>(std::ceil(longest / MoveSubstep)));
    const float stepX = moveX / static_cast<float>(steps);
    const float stepY = moveY / static_cast<float>(steps);

    for (int i = 0; i < steps; ++i)
    {
        // 가로와 세로를 따로 움직이고 따로 밀어낸다. 그래야 벽에 막혀도 위아래로는 미끄러진다.
        if (!result.blockedX && stepX != 0.0f)
        {
            feetX += stepX;
            const Level::Overlap hit = FindLevelOverlap();
            if (hit.hit && !TryStepUp(hit.minTop))
            {
                // 부딪힌 곳의 옆면에 몸통 옆면을 딱 붙인다.
                feetX = stepX > 0.0f ? hit.minLeft - bodyHalfWidth : hit.maxRight + bodyHalfWidth;
                result.blockedX = true;
            }
        }
        if (!result.blockedY && stepY != 0.0f)
        {
            feetY += stepY;
            const Level::Overlap hit = FindLevelOverlap();
            if (hit.hit)
            {
                // 떨어지다 바닥에 닿으면 발바닥을 그 윗면에, 올라가다 천장에 닿으면 머리를 그 아랫면에 둔다.
                feetY = stepY > 0.0f ? hit.minTop : hit.maxBottom + bodyHeight;
                result.blockedY = true;
            }
        }
    }
    return result;
}

bool CharacterBase::TryStepUp(float obstacleTop)
{
    // 낮은 턱(계단 한 칸 등)은 벽으로 막지 않고 그 위로 올라선다. 뛰어오르는 중에는 하지 않는다.
    const float rise = feetY - obstacleTop;
    if (velocityY < 0.0f || rise <= 0.0f || rise > MaxStepUp)
    {
        return false;
    }
    const float oldFeetY = feetY;
    feetY = obstacleTop;
    if (OverlapsLevel())
    {
        feetY = oldFeetY;  // 올라선 자리도 막혀 있으면 (머리 위가 낮으면) 그냥 벽이다
        return false;
    }
    return true;
}

Level::Overlap CharacterBase::FindLevelOverlap() const
{
    return level->FindOverlap(feetX - bodyHalfWidth, feetY - bodyHeight, feetX + bodyHalfWidth, feetY);
}

bool CharacterBase::OverlapsLevel() const
{
    return level && level->OverlapsSolid(feetX - bodyHalfWidth, feetY - bodyHeight,
                                         feetX + bodyHalfWidth, feetY);
}

bool CharacterBase::IsOnGround() const
{
    // 위로 튀어 오르는 순간(속도가 위쪽)은 아직 바닥 높이여도 땅에 있는 게 아니다.
    if (velocityY < 0.0f || !level)
    {
        return false;
    }
    // 발바닥 바로 아래 1px 줄이 막힌 칸과 겹치면 서 있는 것이다.
    return level->OverlapsSolid(feetX - bodyHalfWidth, feetY, feetX + bodyHalfWidth, feetY + 1.0f);
}

void CharacterBase::ApplyGravity(float deltaTime)
{
    // 땅에 서 있으면 아무것도 안 한다. 단, 막 뛰어오른 순간(속도가 위쪽)은 붙잡지 않는다.
    if (IsOnGround())
    {
        velocityY = 0.0f;
        return;
    }

    velocityY = std::min(velocityY + Gravity * deltaTime, MaxFallSpeed);

    // 바닥에 닿으면(떨어지다 막힘) 착지, 천장에 닿으면(올라가다 막힘) 거기서 떨어지기 시작한다.
    if (MoveBy(0.0f, velocityY * deltaTime).blockedY)
    {
        velocityY = 0.0f;
    }
}
