#include "Game/Kunai.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Paths.h"
#include "Game/World.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    constexpr float Speed = 1400.0f;  // 초당 이동 픽셀

    // 스프라이트 규격: 48x16, 오른쪽을 향함, 기준점은 가운데 (PLAN.md "게임용 스프라이트 규격")
    constexpr float SpriteWidth = 48.0f;
    constexpr float SpriteHeight = 16.0f;

    constexpr float TipDistance = 24.0f;  // 가운데에서 칼끝까지 거리
    constexpr float StickDepth = 6.0f;    // 박힐 때 칼끝이 벽 안으로 들어가는 깊이

    // 칼끝이 (fromX, fromY)에서 (toX, toY)로 움직일 때, 박히는 경계를 처음 넘는 비율(0~1).
    // 넘지 않으면 1보다 큰 값을 돌려준다.
    float FindWallHit(float fromX, float fromY, float toX, float toY)
    {
        const float left = -StickDepth;
        const float right = World::Width + StickDepth;
        const float top = -StickDepth;
        const float bottom = World::GroundY + StickDepth;

        float hit = 2.0f;
        // 한 축씩 본다: 경계 밖으로 나갔으면 "얼마만큼 움직였을 때 경계에 닿았는지"를 구한다.
        if (toX < left)   { hit = std::min(hit, (left - fromX) / (toX - fromX)); }
        if (toX > right)  { hit = std::min(hit, (right - fromX) / (toX - fromX)); }
        if (toY < top)    { hit = std::min(hit, (top - fromY) / (toY - fromY)); }
        if (toY > bottom) { hit = std::min(hit, (bottom - fromY) / (toY - fromY)); }
        // 던진 순간 이미 벽 안이면 비율이 음수가 되므로, 제자리에 박히게 0으로 자른다.
        return std::max(hit, 0.0f);
    }
}

bool Kunai::Initialize(ID3D11Device* device)
{
    if (!texture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\kunai.png"))
    {
        fputs("[Kunai] Failed to load kunai.png.\n", stderr);
        return false;
    }
    return true;
}

void Kunai::Throw(float startX, float startY, float newDirectionX, float newDirectionY)
{
    // 방향 벡터를 길이 1로 만든다(정규화). 그래야 대각선도 수평과 같은 속도로 난다.
    const float length = std::sqrt(newDirectionX * newDirectionX + newDirectionY * newDirectionY);
    if (length <= 0.0f)
    {
        return;
    }
    directionX = newDirectionX / length;
    directionY = newDirectionY / length;

    // 그림은 오른쪽을 향하므로, 방향 벡터의 각도만큼 돌려서 그린다.
    rotation = std::atan2(directionY, directionX);

    x = startX;
    y = startY;
    state = State::Flying;
}

void Kunai::Remove()
{
    state = State::None;
}

void Kunai::Stop()
{
    // 박힌 것과 똑같이 더는 움직이지 않게 한다.
    if (state == State::Flying)
    {
        state = State::Stuck;
    }
}

void Kunai::Update(float deltaTime)
{
    if (state != State::Flying)
    {
        return;
    }

    // 속도 = 방향 × 빠르기. 이번 프레임에 움직일 거리는 속도 × 시간이다.
    const float moveX = directionX * Speed * deltaTime;
    const float moveY = directionY * Speed * deltaTime;

    // 빠른 물체는 한 프레임에 벽을 건너뛸 수 있으므로, 도착점만 보지 않고 지나온 선을 검사한다.
    const float tipX = x + directionX * TipDistance;
    const float tipY = y + directionY * TipDistance;
    const float hit = FindWallHit(tipX, tipY, tipX + moveX, tipY + moveY);

    if (hit <= 1.0f)
    {
        // 경계에 닿는 지점까지만 움직이고 박힌다.
        x += moveX * hit;
        y += moveY * hit;
        state = State::Stuck;
    }
    else
    {
        x += moveX;
        y += moveY;
    }
}

void Kunai::Draw(SpriteRenderer& spriteRenderer) const
{
    if (state == State::None)
    {
        return;
    }

    // 기준점이 가운데이므로 왼쪽 위 = 가운데 - 크기의 절반.
    spriteRenderer.Draw(texture,
                        std::round(x - SpriteWidth * 0.5f), std::round(y - SpriteHeight * 0.5f),
                        SpriteWidth, SpriteHeight,
                        false, UvRect{}, rotation);
}
