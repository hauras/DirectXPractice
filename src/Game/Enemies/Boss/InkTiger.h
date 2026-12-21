#pragma once
#include "Game/Enemies/Boss/BossBase.h"

class InkTiger final : public BossBase
{
public:
    explicit InkTiger(const EnemyResources& resources)
        : BossBase(resources, EnemyType::Tiger, 2.95f, BossPattern::Tiger()) {}

    void OnAwakeningBlast(float playerX);
    bool IsDamageLocked() const override { return !IsStaggered() && BossBase::IsDamageLocked(); }
    void Draw(SpriteRenderer& renderer) const override;
    bool PushesPlayer() const override;

private:
    void UpdateBehavior(float dt, float x, float y) override;
    bool DrawCustomBody(SpriteRenderer& renderer, const SpriteTint& tint) const override;
    void PrepareBeat(float targetX);
    void StartStrike();
    void UpdateStrike(float dt, float targetX, float targetY);
    void DrawFury(SpriteRenderer& renderer) const;
    float Edge(float x) const;
    bool furious = false;
    Move action = Move::Phase;
    int beat = 0;
    float warning = 0, duration = 0, rest = 0;
    float from = 0, destination = 0, trailStart = 0;
    bool connected = false;
    static constexpr float Exhaustion = 2.f;
    void DrawSequence(SpriteRenderer& renderer, float time) const override;
};
