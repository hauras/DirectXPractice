#pragma once
#include "Game/Enemies/Boss/BossBase.h"

class InkPainter final : public BossBase
{
public:
    explicit InkPainter(const EnemyResources& resources)
        : BossBase(resources, EnemyType::Painter, 1.0f, BossPattern::Painter()) {}

    void Draw(SpriteRenderer& renderer) const override;
    void SyncArena(Level& arena, EnemyList& enemies, float playerY);
    void BreakStone(Level& arena);
    int Hint() const;
    bool IsDamageLocked() const override { return BossBase::IsDamageLocked() || Flooding(); }
private:
    int DamageTaken(int damage, int hp) const override
    {
        return BossBase::DamageTaken(broken ? (damage * 3 + 1) / 2 : damage, hp);
    }
    void UpdateBehavior(float dt, float x, float y) override;
    bool DrawCustomBody(SpriteRenderer& renderer, const SpriteTint& tint) const override;
    void BeginPattern(float x);
    void DrawSpell(SpriteRenderer& renderer) const;
    float InkTop() const;
    Move action = Move::Phase;
    float warning = 0, duration = 0, recovery = 0;
    float target = 0, mirror = 0, stoneX = 0;
    int beat = 0;
    int stoneHits = 0;
    bool summon = false, broken = false, revealed = false;
    bool Flooding() const { return action == Move::Flood && GetState() != State::Recover; }
    void DrawSequence(SpriteRenderer& renderer, float time) const override;
};
