#pragma once
#include "Game/Enemies/InkEnemy.h"
#include "Game/Enemies/Boss/BossPattern.h"
#include <utility>

class BossBase : public InkEnemy
{
public:
    static constexpr float EntranceTime = 3.6f;
    bool IsBoss() const final { return true; }
    bool IsDamageLocked() const override { return transitioning || PhaseDue(); }
    bool IsHeavy() const final { return true; }
    void DrawEntrance(SpriteRenderer& renderer, float time) const final;

protected:
    BossBase(const EnemyResources& r, EnemyType type, float pulse, BossPattern pattern)
        : InkEnemy(r, type), pulseTime(pulse), pattern(std::move(pattern)) {}
    std::size_t PhaseNumber() const { return pattern.PhaseNumber(); }
    bool PhaseDue() const { return pattern.PhaseDue(HealthRatio()); }
    Move NextMove(float distance = -1.f) final
    {
        const Move next = pattern.Next(HealthRatio(), distance);
        transitioning = next == Move::Phase;
        return next;
    }
    int DamageTaken(int damage, int hp) const override
    {
        // 예고와 공격 중에는 피해를 줄이고 후딜에는 전부 받는다.
        if (GetState() == State::Windup || GetState() == State::Strike)
            damage = (damage + 1) / 2;
        return std::min(damage, std::max(0, hp - pattern.HealthFloor(stats.maxHealth)));
    }
    float ShotSpeed() const final { return pattern.ShotSpeed(); }
    virtual void DrawSequence(SpriteRenderer& renderer, float time) const = 0;
    void Pose(SpriteRenderer& renderer, const Texture& sheet, float t, float x,
              float scale, bool flip, float alpha) const;


private:
    bool transitioning = false;
    float pulseTime;
    BossPattern pattern;
};
