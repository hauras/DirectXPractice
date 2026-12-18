#pragma once
#include "Game/Enemies/EnemyType.h"
#include "Game/Enemies/InkMove.h"
#include "Game/Enemies/Enemy.h"

class InkEnemy : public Enemy
{
public:
    InkEnemy(const EnemyResources& resources, EnemyType kind);
    void Update(float dt, float x, float y) override;
    void Draw(SpriteRenderer& renderer) const override;
protected:
    using Move = InkMove;
    virtual Move NextMove(float distance);
    virtual float ShotSpeed() const { return 345.f; }
    static UvRect Frame(float progress);

    void ClearShot() { shotActive = false; splash = 0; }
    void UpdateBehavior(float dt, float x, float y) override;
    bool GetOverrideFrame(const Texture*& texture, UvRect& uv) const override;
private:
    void BeginStrike(float x, float y);
    void Melee(float forward, float back, float height);
    void UpdateShot(float dt, float x, float y);
    void DrawWarning(SpriteRenderer& renderer) const;
    float WarpDestination(float targetX) const;
    float warningTargetX = 0;

    EnemyType kind;
    float rearTime = 0.f;
    Move move = Move::Sweep;
    float stride = 0.0f;
    float shotX = 0, shotY = 0, speedX = 0, speedY = 0, shotTime = 0, splash = 0;
    bool shotActive = false;
};
