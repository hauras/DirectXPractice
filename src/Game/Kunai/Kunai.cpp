#include "Game/Kunai/Kunai.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "Core/Paths.h"
#include "Game/Enemies/Enemy.h"
#include "Game/Kunai/ExplosiveKunai.h"  // CreateKunai가 자식을 만든다 (부모 헤더는 자식을 모른다)
#include "Game/World/Level.h"
#include "Game/Kunai/PiercingKunai.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    constexpr float Speed = 1400.0f;  // 초당 이동 픽셀

    // 스프라이트 규격: 48x16, 오른쪽을 향함, 기준점은 가운데
    constexpr float SpriteWidth = 48.0f;
    constexpr float SpriteHeight = 16.0f;
    constexpr float TrailLife = 0.06f;
    constexpr float TrailMaxLength = Speed * TrailLife;
    constexpr float TrailHeight = 9.0f;
    constexpr float TrailAnchor = 12.0f;  // 쿠나이 중심에서 손잡이 쪽

    constexpr float TipDistance = 24.0f;  // 가운데에서 칼끝까지 거리
    constexpr float StickDepth = 6.0f;    // 박힐 때 칼끝이 벽 안으로 들어가는 깊이
    constexpr float SampleStep = 2.0f;    // 칼끝이 지나는 선을 이 간격으로 검사한다
}

const KunaiInfo& GetKunaiInfo(KunaiKind kind)
{
    // KunaiKind 순서대로 적는다.
    static const KunaiInfo infos[KunaiKindCount] = {
        {0.0f},   // Normal
        {35.0f},  // Explosive
        {25.0f},  // Piercing
    };
    return infos[static_cast<int>(kind)];
}

bool KunaiResources::Load(ID3D11Device* device)
{
    const std::wstring folder = GetExecutableDirectory() + L"assets\\sprites\\";
    if (!normal.Load(device, folder + L"kunai.png") ||
        !explosive.Load(device, folder + L"kunai_explosive_plum.png") ||
        !piercing.Load(device, folder + L"kunai_piercing.png") ||
        !trail.Load(device, folder + L"dash_streak.png") ||
        !pierceTrail.Load(device, folder + L"pierce_trail.png") ||
        !pierceImpact.Load(device, folder + L"pierce_impact.png"))
    {
        fputs("[Kunai] Failed to load kunai sprites.\n", stderr);
        return false;
    }
    return true;
}

std::unique_ptr<Kunai> CreateKunai(KunaiKind kind, const KunaiResources& resources)
{
    switch (kind)
    {
    case KunaiKind::Explosive:
        return std::make_unique<ExplosiveKunai>(resources);
    case KunaiKind::Piercing:
        return std::make_unique<PiercingKunai>(resources);
    case KunaiKind::Normal:
    default:
        return std::make_unique<Kunai>(resources);
    }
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
    launchX = startX;
    launchY = startY;
    trailLength = 0.0f;
    trailTimeRemaining = 0.0f;
    normalX = 0.0f;
    normalY = 0.0f;
    stuckEnemy = nullptr;  // 새로 던지면 예전에 박혔던 적은 잊는다
    state = State::Flying;
}

void Kunai::Remove()
{
    state = State::None;
    stuckEnemy = nullptr;
}

void Kunai::Stop()
{
    // 박힌 것과 똑같이 더는 움직이지 않게 한다. 붙은 면은 없다.
    if (state == State::Flying)
    {
        state = State::Stuck;
        normalX = 0.0f;
        normalY = 0.0f;
        surfaceX = x;
        surfaceY = y;
    }
}

void Kunai::Update(float deltaTime, const Level& level, EnemyList& enemies)
{
    UpdateEffects(deltaTime);  // 어떤 상태든 자식 이펙트(관통 섬광)의 시간은 흐른다

    if (state != State::Flying)
    {
        trailTimeRemaining = std::max(0.0f, trailTimeRemaining - deltaTime);
    }

    if (state == State::StuckEnemy)
    {
        x = stuckEnemy->GetFeetX() + stickOffsetX;
        y = stuckEnemy->GetFeetY() + stickOffsetY;
        UpdateStuck(deltaTime);  // 적을 따라 움직인 자리에서 (폭화는 여기서 터진다)
        return;
    }
    if (state == State::Stuck)
    {
        UpdateStuck(deltaTime);  // 벽·바닥에 박힌 것도
        return;
    }
    if (state != State::Flying)
    {
        return;
    }

    const float distance = Speed * deltaTime;
    const float tipX = x + directionX * TipDistance;
    const float tipY = y + directionY * TipDistance;

    // 던진 순간 칼끝이 이미 벽 안이면(벽에 붙어서 던짐) 그 자리에 박힌다.
    if (level.IsSolidAt(tipX, tipY))
    {
        // 날아온 방향의 반대쪽을 면으로 본다. 더 크게 움직인 축을 고른다.
        if (std::fabs(directionX) >= std::fabs(directionY))
        {
            normalX = directionX > 0.0f ? -1.0f : 1.0f;
            normalY = 0.0f;
        }
        else
        {
            normalX = 0.0f;
            normalY = directionY > 0.0f ? -1.0f : 1.0f;
        }
        surfaceX = tipX;
        surfaceY = tipY;
        state = State::Stuck;
        return;
    }

    // 빠른 물체는 한 프레임에 칸을 건너뛸 수 있으므로, 도착점만 보지 않고
    // 칼끝이 지나는 선을 짧은 간격으로 따라가며 막힌 칸에 처음 들어가는 곳을 찾는다.
    const int steps = std::max(1, static_cast<int>(std::ceil(distance / SampleStep)));
    float previousX = tipX;
    float previousY = tipY;
    for (int i = 1; i <= steps; ++i)
    {
        const float travelled = distance * static_cast<float>(i) / static_cast<float>(steps);
        const float sampleX = tipX + directionX * travelled;
        const float sampleY = tipY + directionY * travelled;

        // 칼끝 점이 어느 적의 몸 상자 안에 들어갔는지 본다. 점 = 크기가 0인 사각형.
        for (const std::unique_ptr<Enemy>& enemy : enemies)
        {
            if (!enemy->Overlaps(sampleX, sampleY, sampleX, sampleY))
            {
                continue;
            }
            // 방패에 막혔다: 표식도 피해도 없이 튕겨 나가 사라진다 (주머니로 돌아온다).
            if (!PassesShield() && enemy->BlocksAttackFrom(launchX))
            {
                enemy->BlockHit(0, launchX);
                Remove();
                return;
            }
            // 기본은 표식 1개 (최대 3), 폭화는 피해와 표식 2개.
            // 관통은 false를 돌려준다: 박히지 않고 다음 적, 다음 검사점으로 계속 간다.
            if (!OnHitEnemy(*enemy, sampleX, sampleY))
            {
                continue;
            }
            x = sampleX + directionX * (StickDepth - TipDistance);
            y = sampleY + directionY * (StickDepth - TipDistance);
            UpdateTrailEnd();
            stuckEnemy = enemy.get();
            stickOffsetX = x - stuckEnemy->GetFeetX();
            stickOffsetY = y - stuckEnemy->GetFeetY();
            state = State::StuckEnemy;
            return;
        }
        Level::SolidRect hitRect;
        if (!level.FindSolidAt(sampleX, sampleY, hitRect))
        {
            previousX = sampleX;
            previousY = sampleY;
            continue;
        }

        // 어느 면으로 들어갔는지: 바로 전 점(빈 곳)에서 지금 점까지 가는 동안
        // 가로선(윗면·아랫면)과 세로선(옆면) 중 "나중에" 넘은 쪽이 들어간 면이다.
        // (사각형 안에 들어가려면 둘 다 넘어야 하고, 마지막으로 넘은 선이 사각형의 테두리다)
        const float lineX = directionX > 0.0f ? hitRect.left : hitRect.right;
        const float lineY = directionY > 0.0f ? hitRect.top : hitRect.bottom;
        const bool outsideX = directionX > 0.0f ? previousX < hitRect.left : previousX >= hitRect.right;
        const bool outsideY = directionY > 0.0f ? previousY < hitRect.top : previousY >= hitRect.bottom;
        // 전 점에서 그 선까지 걸리는 거리 비율. 이미 선 안쪽이었으면 그 선은 이번에 넘은 게 아니다.
        const float crossX = outsideX && directionX != 0.0f ? (lineX - previousX) / directionX : -1.0f;
        const float crossY = outsideY && directionY != 0.0f ? (lineY - previousY) / directionY : -1.0f;
        const bool horizontalFace = crossY >= crossX;  // true면 바닥·천장(가로 면), false면 벽(세로 면)

        if (horizontalFace)
        {
            normalX = 0.0f;
            normalY = directionY > 0.0f ? -1.0f : 1.0f;
            // 위에서 떨어지면 그 사각형의 윗면, 아래에서 올라가면 아랫면이다.
            surfaceY = lineY;
            surfaceX = previousX + directionX * ((surfaceY - previousY) / directionY);
        }
        else
        {
            normalX = directionX > 0.0f ? -1.0f : 1.0f;
            normalY = 0.0f;
            surfaceX = lineX;
            surfaceY = previousY + directionY * ((surfaceX - previousX) / directionX);
        }

        // 칼끝이 면에서 StickDepth만큼 들어간 자리에 박는다.
        x = surfaceX + directionX * (StickDepth - TipDistance);
        y = surfaceY + directionY * (StickDepth - TipDistance);
        UpdateTrailEnd();
        state = State::Stuck;
        return;
    }

    // 속도 = 방향 × 빠르기. 이번 프레임에 움직일 거리는 속도 × 시간이다.
    x += directionX * distance;
    y += directionY * distance;
    UpdateTrailEnd();
}

void Kunai::ForgetEnemy(const Enemy* enemy)
{
    if (state == State::StuckEnemy && stuckEnemy == enemy)
    {
        Remove();
    }
}

void Kunai::UpdateTrailEnd()
{
    const float travelled = (x - launchX) * directionX + (y - launchY) * directionY;
    trailLength = std::max(0.0f, std::min(travelled, GetTrailStyle().maxLength));
    trailEndX = x - directionX * TrailAnchor;
    trailEndY = y - directionY * TrailAnchor;
    trailTimeRemaining = TrailLife;
}

Kunai::TrailStyle Kunai::GetTrailStyle() const
{
    // 기본 쿠나이: 짧은 분홍 궤적
    return TrailStyle{&resources.trail, SpriteTint{0.95f, 0.52f, 0.88f, 0.7f, 0.65f}, TrailMaxLength, TrailHeight};
}

void Kunai::Draw(SpriteRenderer& spriteRenderer) const
{
    if (trailLength > 0.0f && trailTimeRemaining > 0.0f)
    {
        const TrailStyle style = GetTrailStyle();
        const float centerX = trailEndX - directionX * trailLength * 0.5f;
        const float centerY = trailEndY - directionY * trailLength * 0.5f;
        SpriteTint tint = style.tint;
        tint.opacity = style.tint.opacity * trailTimeRemaining / TrailLife;  // 박히면 짧게 흐려진다
        spriteRenderer.Draw(*style.texture, centerX - trailLength * 0.5f, centerY - style.height * 0.5f,
                            trailLength, style.height, false, UvRect{}, rotation, tint);
    }

    // 쿠나이가 없어도(None) 남은 이펙트는 그린다. 그래서 아래 return보다 위에 둔다.
    DrawEffects(spriteRenderer);

    if (state == State::None)
    {
        return;
    }

    // 기준점이 가운데이므로 왼쪽 위 = 가운데 - 크기의 절반.
    spriteRenderer.Draw(GetSprite(),
                        std::round(x - SpriteWidth * 0.5f), std::round(y - SpriteHeight * 0.5f),
                        SpriteWidth, SpriteHeight,
                        false, UvRect{}, rotation);
}
