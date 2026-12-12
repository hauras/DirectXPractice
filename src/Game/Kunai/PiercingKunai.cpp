#include "Game/Kunai/PiercingKunai.h"
#include <algorithm>
#include <cmath>
#include "Game/Enemies/Enemy.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    constexpr int HitDamage = 6;            // 뚫은 적마다 (표식은 1개씩)
    constexpr float ImpactSize = 64.0f;     // pierce_impact.png 한 칸
    constexpr int ImpactFrames = 4;
    constexpr float ImpactFrameTime = 0.04f;
    constexpr float TrailLength = 260.0f;   // 기본 쿠나이 궤적(84)보다 훨씬 길게
    constexpr float TrailHeight = 16.0f;    // pierce_trail.png 높이
    constexpr float TrailOpacity = 0.9f;
}

bool PiercingKunai::OnHitEnemy(Enemy& enemy, float hitX, float hitY)
{
    if (std::find(piercedEnemies.begin(), piercedEnemies.end(), &enemy) != piercedEnemies.end())
    {
        return false;  // 이미 뚫은 적: 그냥 지나간다
    }
    piercedEnemies.push_back(&enemy);

    enemy.AddMark();
    enemy.TakeDamage(HitDamage, launchX);  // 던진 쪽 반대로 밀린다
    impacts.push_back(Impact{hitX, hitY, GetRotation(), 0.0f});    return false;  // 박히지 않고 계속 날아간다
}

void PiercingKunai::UpdateEffects(float deltaTime)
{
    for (Impact& impact : impacts)
    {
        impact.age += deltaTime;
    }
    impacts.erase(std::remove_if(impacts.begin(), impacts.end(),
                                 [](const Impact& impact) { return impact.age >= ImpactFrames * ImpactFrameTime; }),
                  impacts.end());
}

Kunai::TrailStyle PiercingKunai::GetTrailStyle() const
{
    SpriteTint tint;  // 그림 색 그대로 (흰 심지 + 연보라)
    tint.opacity = TrailOpacity;
    return TrailStyle{&resources.pierceTrail, tint, TrailLength, TrailHeight};
}

void PiercingKunai::DrawEffects(SpriteRenderer& spriteRenderer) const
{
    if (impacts.empty())
    {
        return;
    }
    // 빛이라 "더하기"로 그린다 (겹칠수록 밝아진다).
    spriteRenderer.SetAdditive(true);    const float frameWidth = 1.0f / static_cast<float>(ImpactFrames);
    for (const Impact& impact : impacts)
    {
        const int frame = std::min(ImpactFrames - 1, static_cast<int>(impact.age / ImpactFrameTime));
        const UvRect uv{static_cast<float>(frame) * frameWidth, 0.0f, frameWidth, 1.0f};
        spriteRenderer.Draw(resources.pierceImpact,
                            std::round(impact.x - ImpactSize * 0.5f), std::round(impact.y - ImpactSize * 0.5f),
                            ImpactSize, ImpactSize, false, uv, impact.rotation);
    }
    spriteRenderer.SetAdditive(false);
}
