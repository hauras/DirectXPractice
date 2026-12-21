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
    constexpr float Speed = 2800.0f;  // 초당 이동 픽셀
    constexpr float AimRadius = 50.0f;
    constexpr float MinAimCosine = 0.98480775f; // 10도
    constexpr float HitRadius = 12.0f;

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
        !fox[0].Load(device, folder + L"kunai_awakened_normal.png") ||
        !fox[1].Load(device, folder + L"kunai_awakened_explosive.png") ||
        !fox[2].Load(device, folder + L"kunai_awakened_piercing.png") ||
        !trail.Load(device, folder + L"dash_streak.png") ||
        !pierceTrail.Load(device, folder + L"pierce_trail.png") ||
        !pierceImpact.Load(device, folder + L"pierce_impact.png"))
    {
        fputs("[Kunai] Failed to load kunai sprites.\n", stderr);
        return false;
    }
    return true;
}

std::unique_ptr<Kunai> CreateKunai(KunaiKind kind, const KunaiResources& resources, bool awakened)
{
    switch (kind)
    {
    case KunaiKind::Explosive:
        return std::make_unique<ExplosiveKunai>(resources, awakened);
    case KunaiKind::Piercing:
        return std::make_unique<PiercingKunai>(resources, awakened);
    case KunaiKind::Normal:
    default:
        return std::make_unique<Kunai>(resources, awakened);
    }
}

void Kunai::ThrowAt(float sx, float sy, float aimX, float aimY, const Level& level, const EnemyList& enemies)
{
    const float dx = aimX - sx, dy = aimY - sy;
    const float length = std::sqrt(dx * dx + dy * dy);
    for (const auto& seal : level.seals)
    {
        if (std::hypot(seal.x-aimX, seal.y-aimY) <= 50.f && std::hypot(seal.x-sx,seal.y-sy)>40.f)
        {
            Throw(sx,sy,seal.x-sx,seal.y-sy);
            aimedSeal = true;
            sealX = seal.x;
            sealY = seal.y;
            return;
        }
    }
    const bool terrain = level.IsSolidAt(aimX, aimY);
    float best = AimRadius * AimRadius;
    float vx = dx, vy = dy;
    if (!terrain && length > 0.0f && !level.IsPathBlocked(sx, sy, aimX, aimY))
    {
        for (const auto& enemy : enemies)
        {
            if (enemy->IsDead())
                continue;
            const float cx = enemy->GetFeetX(), cy = enemy->GetFeetY() - enemy->GetBodyHeight() * 0.5f;
            const float ex = cx - sx, ey = cy - sy;
            const float distance = (cx - aimX) * (cx - aimX) + (cy - aimY) * (cy - aimY);
            if (distance > best || dx * ex + dy * ey < MinAimCosine * length * std::sqrt(ex * ex + ey * ey))
                continue;
            if (level.IsPathBlocked(sx, sy, cx, cy))
                continue;
            best = distance;
            vx = dx + (ex - dx) * 0.65f;
            vy = dy + (ey - dy) * 0.65f;
        }
    }
    Throw(sx, sy, vx, vy);
    terrainAim = terrain;
}

void Kunai::Throw(float startX, float startY, float newDirectionX, float newDirectionY)
{
    // 방향 벡터를 길이 1로 만든다(정규화). 그래야 대각선도 수평과 같은 속도로 난다.
    const float length = std::sqrt(newDirectionX * newDirectionX + newDirectionY * newDirectionY);
    if (length <= 0.0f)
    {
        return;
    }
    stoneHit = onSeal = aimedSeal = false;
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
    chain = false;
    dashRequested = false;
    terrainAim = false;
    state = State::Flying;
}

void Kunai::Remove()
{
    stoneHit = onSeal = false;
    state = State::None;
    chain = false;
    dashRequested = false;
    stuckEnemy = nullptr;
}

bool Kunai::ConsumeDashRequest()
{
    if (!dashRequested || (!IsStuck() && !IsStuckInEnemy()))
        return false;
    dashRequested = false;
    return true;
}

void Kunai::Update(float deltaTime, const Level& level, EnemyList& enemies)
{
    // 벼루가 노출되거나 사라질 때, 이미 날아가던 쿠나이에 잘못된 조준 보정이 남지 않도록 한다.
    if (aimedSeal && std::none_of(level.seals.begin(),level.seals.end(),[&](const Level::Seal& s)
        { return s.x==sealX && s.y==sealY; }))
        aimedSeal = false;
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
        if (onSeal && level.seals.empty()) { Remove(); return; }
        UpdateStuck(deltaTime);  // 벽·바닥에 박힌 것도
        return;
    }
    if (state != State::Flying)
    {
        return;
    }

    const float distance = Speed * (chain ? 1.5f : 1.f) * deltaTime;
    const float tipX = x + directionX * TipDistance;
    const float tipY = y + directionY * TipDistance;

    // 맵 밖의 투명 벽은 캐릭터 이동만 막는다. 쿠나이는 경계를 벗어나면 회수한다.
    const auto outsideMap = [&level](float px, float py)
    {
        return px < 0.0f || py < 0.0f || px >= level.GetWidth() || py >= level.GetHeight();
    };
    if (outsideMap(tipX, tipY))
    {
        Remove();
        return;
    }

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
        if (outsideMap(sampleX, sampleY))
        {
            x = sampleX - directionX * TipDistance;
            y = sampleY - directionY * TipDistance;
            Remove();
            return;
        }

        for (const auto& seal : level.seals)
        {
            if (aimedSeal && (seal.x!=sealX || seal.y!=sealY)) continue;
            if (std::hypot(seal.x-launchX,seal.y-launchY) <= 40.f ||
                std::hypot(sampleX-seal.x,sampleY-seal.y) > 29.f) continue;
            surfaceX = seal.x;
            surfaceY = seal.y;
            normalY = -1;
            x = surfaceX-directionX*TipDistance;
            y = surfaceY-directionY*TipDistance;
            stoneHit = seal.stone;
            onSeal = true;
            state = State::Stuck;
            UpdateTrailEnd();
            return;
        }
        Level::SolidRect hitRect;
        const bool hitTerrain = level.FindSolidAt(sampleX, sampleY, hitRect);
        // 지형을 직접 찍으면 기존 점 판정을 유지한다.
        const float radius = terrainAim ? 0.0f : HitRadius;
        for (const std::unique_ptr<Enemy>& enemy : enemies)
        {
            if (hitTerrain || (aimedSeal && !level.seals.empty()))
                break;
            if (!enemy->Overlaps(sampleX - radius, sampleY - radius, sampleX + radius, sampleY + radius))
            {
                continue;
            }
            const float half = enemy->GetBodyHalfWidth();
            const float hitX = std::max(enemy->GetFeetX() - half, std::min(sampleX, enemy->GetFeetX() + half));
            const float hitY = std::max(enemy->GetFeetY() - enemy->GetBodyHeight(), std::min(sampleY, enemy->GetFeetY()));
            const float dx = sampleX - hitX, dy = sampleY - hitY;
            if (dx * dx + dy * dy > radius * radius ||
                ((dx != 0 || dy != 0) && level.IsPathBlocked(sampleX, sampleY, hitX, hitY)))
                continue;
            // 방패도 이동 지점으로 쓴다. 막힌 투척 자체는 피해와 표식이 없다.
            if (!PassesShield() && enemy->BlocksAttackFrom(launchX))
            {
                enemy->BlockHit(0, launchX);
            }
            // 기본은 표식 1개 (최대 3), 폭화는 피해와 표식 2개.
            // 관통은 false를 돌려준다: 박히지 않고 다음 적, 다음 검사점으로 계속 간다.
            else if (!OnHitEnemy(*enemy, hitX, hitY))
            {
                continue;
            }
            x = hitX + directionX * (StickDepth - TipDistance);
            y = hitY + directionY * (StickDepth - TipDistance);
            UpdateTrailEnd();
            stuckEnemy = enemy.get();
            stickOffsetX = x - stuckEnemy->GetFeetX();
            stickOffsetY = y - stuckEnemy->GetFeetY();
            state = State::StuckEnemy;
            if (chain) RequestDash();
            return;
        }
        if (!hitTerrain)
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
        Recall();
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
        if (awakened)
            tint = Kind() == KunaiKind::Piercing ? SpriteTint{.78f,.62f,1,.42f,1} : SpriteTint{1,.22f,.64f,.76f,1};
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
