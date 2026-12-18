#pragma once
#include "Game/Enemies/EnemyType.h"
#include "Game/Enemies/Enemy.h"
#include <array>

class InkRaider final : public Enemy
{
public:
    InkRaider(const EnemyResources& resources, EnemyType type, const EnemyList& room);
    void Update(float dt, float x, float y) override;
    void Draw(SpriteRenderer& renderer) const override;
private:
    struct Shot
    {
        float x = 0, y = 0, vx = 0, vy = 0, age = 0, impact = 0;
        bool active = false;
    };
    void UpdateBehavior(float dt, float x, float y) override;
    bool GetOverrideFrame(const Texture*& texture, UvRect& uv) const override;
    void Launch(int index, float x, float y);
    void Detonate(float x, float y);
    const EnemyType kind;
    const EnemyList& room;
    std::array<Shot, 3> shots{};
    float aimX = 0, aimY = 0;
    int fired = 0;
    float alert = 0, explosion = 0;
    bool chasing = false;
};
