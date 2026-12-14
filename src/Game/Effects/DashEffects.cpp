#include "Game/Effects/DashEffects.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Paths.h"
#include "Game/Characters/CharacterBase.h"

namespace
{
    // 잔상은 캐릭터 그림을 그대로 쓰므로 캐릭터 스프라이트 규격을 따른다.
    constexpr float FrameSize = CharacterBase::DrawSize;  // 캐릭터와 같은 배율
    constexpr float PivotX = CharacterBase::DrawPivotX;
    constexpr float PivotY = CharacterBase::DrawPivotY;
    constexpr float BodyCenterY = 56.0f * CharacterBase::Scale;  // 발에서 몸 가운데까지 (빛줄기·꽃잎 높이)

    // 잔상: 연보라 단색 실루엣이 지나간 길에 일정한 간격으로 남았다가 흐려진다.
    constexpr float GhostSpacing = 90.0f * CharacterBase::Scale;  // 잔상 사이 거리 (픽셀)
    constexpr float GhostLife = 0.45f;     // 사라질 때까지 걸리는 시간
    constexpr float GhostOpacity = 0.55f;  // 처음 투명도
    constexpr SpriteTint GhostColor{0.45f, 0.32f, 0.78f, 1.0f, 1.0f};

    // 회피 잔상: 흰 단색 실루엣. 돌진 잔상보다 빨리 사라져서 끊긴 발자국처럼 보인다.
    constexpr SpriteTint DodgeGhostColor{1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    constexpr float DodgeGhostLife = 0.25f;
    constexpr float DodgeGhostOpacity = 0.5f;
    // 완벽 회피: 피한 자리에 남는 크고 밝은 흰 잔상. 발을 기준으로 이만큼 커진다.
    constexpr float PerfectGhostLife = 0.4f;
    constexpr float PerfectGhostOpacity = 0.9f;
    constexpr float PerfectGhostScale = 1.25f;

    // 빛줄기: 출발점부터 지금 위치까지 이어지고, 도착하면 가늘어지며 사라진다.
    constexpr float StreakThickness = 14.0f;
    constexpr float StreakLife = 0.30f;

    // 꽃잎
    constexpr float PetalSize = 16.0f;     // petal.png 한 칸
    constexpr int PetalFrameCount = 4;
    constexpr float PetalSpacing = 28.0f;  // 지나간 길에 꽃잎을 남기는 간격
    constexpr int PetalBurstCount = 10;    // 도착할 때 터지는 꽃잎 수
    constexpr float PetalGravity = 140.0f; // 꽃잎은 가벼워서 천천히 떨어진다
    constexpr float PetalDrag = 2.5f;      // 초당 속도가 줄어드는 비율 (공기 저항)

    bool LoadEffect(Texture& texture, ID3D11Device* device, const wchar_t* fileName)
    {
        if (!texture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\" + fileName))
        {
            fprintf(stderr, "[DashEffects] Failed to load %ls.\n", fileName);
            return false;
        }
        return true;
    }
}

bool DashEffects::Initialize(ID3D11Device* device)
{
    return LoadEffect(petalTexture, device, L"petal.png") &&
           LoadEffect(streakTexture, device, L"dash_streak.png");
}

float DashEffects::Random(float low, float high)
{
    return std::uniform_real_distribution<float>(low, high)(random);
}

void DashEffects::OnDashStart(float feetX, float feetY)
{
    // 처음 움직이는 순간 출발점에 잔상과 꽃잎이 바로 하나씩 남도록 간격을 꽉 채워 둔다.
    distanceSinceGhost = GhostSpacing;
    distanceSincePetal = PetalSpacing;

    streak.active = true;
    streak.foxfire = false;
    streak.finished = false;
    streak.age = 0.0f;
    streak.startX = streak.endX = feetX;
    streak.startY = streak.endY = feetY - BodyCenterY;
}

void DashEffects::OnDashMove(float fromX, float fromY, float toX, float toY,
                             bool flipX, const UvRect& uv, float rotation)
{
    streak.endX = toX;
    streak.endY = toY - BodyCenterY;

    const float moveX = toX - fromX;
    const float moveY = toY - fromY;
    const float length = std::sqrt(moveX * moveX + moveY * moveY);
    if (length <= 0.0f)
    {
        return;
    }

    // 한 프레임에 수백 픽셀을 가므로, 지나온 선 위에 간격마다 하나씩 놓는다.
    // 남은 거리(distanceSince...)가 간격을 넘을 때마다, 넘은 만큼 뒤로 돌아간 자리에 놓는다.
    distanceSinceGhost += length;
    while (distanceSinceGhost >= GhostSpacing)
    {
        distanceSinceGhost -= GhostSpacing;
        const float t = (length - distanceSinceGhost) / length;
        ghosts.push_back(Ghost{fromX + moveX * t, fromY + moveY * t, flipX, uv, rotation, 0.0f,
                               GhostColor, GhostLife, GhostOpacity, 1.0f});
    }

    distanceSincePetal += length;
    while (distanceSincePetal >= PetalSpacing)
    {
        distanceSincePetal -= PetalSpacing;
        const float t = (length - distanceSincePetal) / length;
        const float x = fromX + moveX * t;
        const float y = fromY + moveY * t - BodyCenterY + Random(-22.0f, 22.0f);
        // 돌진 방향으로 살짝 끌려가다가 흩날린다.
        SpawnPetal(x, y, moveX / length * Random(20.0f, 90.0f) + Random(-30.0f, 30.0f),
                   Random(-60.0f, 10.0f));
    }
}

void DashEffects::OnDashArrive(float feetX, float feetY, bool foxfire)
{
    streak.foxfire = foxfire;
    streak.finished = true;
    streak.age = 0.0f;

    // 도착 지점에서 꽃잎이 사방으로 한 번 터진다.
    BurstPetals(feetX, feetY);
}

void DashEffects::SpawnDodgeGhost(float feetX, float feetY, bool flipX, const UvRect& uv)
{
    ghosts.push_back(Ghost{feetX, feetY, flipX, uv, 0.0f, 0.0f,
                           DodgeGhostColor, DodgeGhostLife, DodgeGhostOpacity, 1.0f});
}

void DashEffects::OnPerfectDodge(float feetX, float feetY, bool flipX, const UvRect& uv)
{
    // 흰 잔상이 크게 한 번 번쩍이고, 이때만 매화 꽃잎이 나와서 "보상"처럼 보이게 한다.
    ghosts.push_back(Ghost{feetX, feetY, flipX, uv, 0.0f, 0.0f,
                           DodgeGhostColor, PerfectGhostLife, PerfectGhostOpacity, PerfectGhostScale});
    BurstPetals(feetX, feetY);
}

void DashEffects::BurstPetals(float feetX, float feetY)
{
    const float centerY = feetY - BodyCenterY;
    for (int i = 0; i < PetalBurstCount; ++i)
    {
        const float angle = Random(0.0f, 6.2832f);
        const float speed = Random(80.0f, 220.0f);
        SpawnPetal(feetX, centerY, std::cos(angle) * speed, std::sin(angle) * speed - 40.0f);
    }
}

void DashEffects::SpawnPetal(float x, float y, float velocityX, float velocityY)
{
    Petal petal{};
    petal.x = x;
    petal.y = y;
    petal.velocityX = velocityX;
    petal.velocityY = velocityY;
    petal.rotation = Random(0.0f, 6.2832f);
    petal.spin = Random(-7.0f, 7.0f);
    petal.frame = static_cast<int>(Random(0.0f, static_cast<float>(PetalFrameCount) - 0.01f));
    petal.age = 0.0f;
    petal.life = Random(0.5f, 0.95f);
    petals.push_back(petal);
}

void DashEffects::Update(float deltaTime)
{
    for (Ghost& ghost : ghosts)
    {
        ghost.age += deltaTime;
    }
    // 수명이 다한 것은 지운다. (remove_if로 뒤로 모은 뒤 한 번에 지운다)
    ghosts.erase(std::remove_if(ghosts.begin(), ghosts.end(),
                                [](const Ghost& ghost) { return ghost.age >= ghost.life; }),
                 ghosts.end());

    const float drag = std::max(0.0f, 1.0f - PetalDrag * deltaTime);
    for (Petal& petal : petals)
    {
        petal.age += deltaTime;
        petal.velocityX *= drag;
        petal.velocityY = petal.velocityY * drag + PetalGravity * deltaTime;
        petal.x += petal.velocityX * deltaTime;
        petal.y += petal.velocityY * deltaTime;
        petal.rotation += petal.spin * deltaTime;
    }
    petals.erase(std::remove_if(petals.begin(), petals.end(),
                                [](const Petal& petal) { return petal.age >= petal.life; }),
                 petals.end());

    if (streak.active && streak.finished)
    {
        streak.age += deltaTime;
        if (streak.age >= StreakLife)
        {
            streak.active = false;
        }
    }
}

void DashEffects::DrawBehind(SpriteRenderer& spriteRenderer, const Texture& dashTexture) const
{
    if (streak.active)
    {
        const float dx = streak.endX - streak.startX;
        const float dy = streak.endY - streak.startY;
        const float length = std::sqrt(dx * dx + dy * dy);
        if (length > 1.0f)
        {
            // 도착한 뒤에는 0 → 1로 늘어나는 값. 가늘어지고 흐려진다.
            const float fade = streak.finished ? streak.age / StreakLife : 0.0f;
            const float thickness = StreakThickness * (1.0f - 0.8f * fade);
            SpriteTint tint{1.0f, 0.44f, 0.71f, 0.65f, 1.0f - fade};
            // 그림은 오른쪽(앞쪽)이 두꺼운 가로 줄이다. 가운데를 축으로 돌므로 가운데에 놓고 돌린다.
            const float centerX = (streak.startX + streak.endX) * 0.5f;
            const float centerY = (streak.startY + streak.endY) * 0.5f;
            if (streak.foxfire)
            {
                const float angle = std::atan2(dy, dx);
                spriteRenderer.SetAdditive(true);
                for (float side : {-1.0f, 1.0f})
                {
                    const float offset = side * (5 + 15 * fade);
                    const SpriteTint rose{1.0f, 0.17f, 0.46f, 0.94f, 0.78f * (1 - fade)};
                    spriteRenderer.Draw(streakTexture, centerX - length * 0.5f - offset * dy / length,
                                        centerY - thickness + offset * dx / length, length, thickness * 2,
                                        false, {}, angle + side * 0.035f, rose);
                }
                spriteRenderer.SetAdditive(false);
            }
            const float aura = thickness * 1.65f;
            spriteRenderer.Draw(streakTexture, centerX - length * 0.5f, centerY - aura * 0.5f,
                                length, aura, false, {}, std::atan2(dy, dx),
                                {0.29f, 0.025f, 0.32f, 1, 0.78f * (1 - fade)});
            spriteRenderer.Draw(streakTexture, centerX - length * 0.5f, centerY - thickness * 0.5f,
                                length, thickness, false, UvRect{}, std::atan2(dy, dx), tint);
            const float core = thickness * 0.26f;
            spriteRenderer.Draw(streakTexture, centerX - length * 0.5f, centerY - core * 0.5f,
                                length, core, false, {}, std::atan2(dy, dx),
                                {1, 0.96f, 1, 1, (1 - fade) * (1 - fade)});
        }
    }

    spriteRenderer.SetSmooth(true);  // 캐릭터처럼 정수 배가 아닌 크기로 줄여 그리므로
    for (const Ghost& ghost : ghosts)
    {
        SpriteTint tint = ghost.color;
        tint.opacity = ghost.opacity * (1.0f - ghost.age / ghost.life);
        // 발을 기준으로 키운다: 발 자리는 그대로이고 몸만 커진다.
        const float size = FrameSize * ghost.scale;
        spriteRenderer.Draw(dashTexture,
                            std::round(ghost.feetX - PivotX * ghost.scale),
                            std::round(ghost.feetY - PivotY * ghost.scale),
                            size, size, ghost.flipX, ghost.uv, ghost.rotation, tint);
    }
    spriteRenderer.SetSmooth(false);
}

void DashEffects::DrawFront(SpriteRenderer& spriteRenderer) const
{
    const float frameWidth = 1.0f / static_cast<float>(PetalFrameCount);
    for (const Petal& petal : petals)
    {
        SpriteTint tint;
        // 수명의 뒤쪽 절반 동안 서서히 사라진다.
        tint.opacity = std::min(1.0f, (petal.life - petal.age) / (petal.life * 0.5f));
        const UvRect uv{static_cast<float>(petal.frame) * frameWidth, 0.0f, frameWidth, 1.0f};
        spriteRenderer.Draw(petalTexture,
                            std::round(petal.x - PetalSize * 0.5f), std::round(petal.y - PetalSize * 0.5f),
                            PetalSize, PetalSize, false, uv, petal.rotation, tint);
    }
}
