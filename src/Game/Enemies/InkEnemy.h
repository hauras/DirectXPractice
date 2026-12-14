#pragma once
#include "Game/Enemies/Enemy.h"

class InkEnemy final : public Enemy
{
public:
    InkEnemy(const EnemyResources& resources, char kind);
    bool IsBoss() const override { return kind == 'T' || kind == 'F'; }
    bool IsHeavy() const override { return IsBoss(); }
    void Update(float dt, float x, float y) override;
    void Draw(SpriteRenderer& renderer) const override;
    void DrawEntrance(SpriteRenderer& renderer, float time) const override;
    static constexpr float EntranceTime = 3.6f;
private:
    enum class Move { Sweep, Throw, Swipe, Charge, Leap, Slam, Paint, Warp, Phase };
    void UpdateBehavior(float dt, float x, float y) override;
    bool GetOverrideFrame(const Texture*& texture, UvRect& uv) const override;
    void BeginStrike(float x, float y);
    void Melee(float forward, float back, float height);
    void UpdateShot(float dt, float x, float y);
    void DrawWarning(SpriteRenderer& renderer) const;
    float WarpDestination(float targetX) const;
    float warningTargetX = 0;

    char kind;
    Move move = Move::Sweep;
    int pattern = 0;
    bool enraged = false;
    float stride = 0.0f;
    float shotX = 0, shotY = 0, speedX = 0, speedY = 0, shotTime = 0, splash = 0;
    bool shotActive = false;
};
