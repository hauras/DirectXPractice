#include "Game/Kunai/ExplosiveKunai.h"
#include "Game/Enemies/Enemy.h"

namespace
{
    constexpr int HitDamage = 8;      // 맞는 순간 피해 (터지는 피해는 Combat.cpp)
    constexpr float FuseTime = 0.6f;  // 박히고 터질 때까지
}

bool ExplosiveKunai::OnHitEnemy(Enemy& enemy, float hitX, float hitY)
{
    Kunai::OnHitEnemy(enemy, hitX, hitY);  // 부모가 하는 것(표식 1개)부터
    enemy.AddMark();                       // 폭화는 1개 더
    enemy.TakeDamage(HitDamage, launchX);  // 던진 쪽 반대로 밀린다
    return true;                           // 박힌다
}

void ExplosiveKunai::UpdateStuck(float deltaTime)
{
    fuseTime += deltaTime;
    if (fuseTime >= FuseTime)
        Recall();
}

void ExplosiveKunai::Recall()
{
    if (fuseTime >= FuseTime || (awakened && (IsStuck() || IsStuckInEnemy())))
    {
        source = GetStuckEnemy();
        explosionPending = true;
        explosionX = GetX();
        explosionY = GetY();
    }
    Remove();
}

bool ExplosiveKunai::ConsumeExplosion(float& outX, float& outY)
{
    if (!explosionPending)
    {
        return false;
    }
    explosionPending = false;
    source = nullptr;
    outX = explosionX;
    outY = explosionY;
    return true;
}
