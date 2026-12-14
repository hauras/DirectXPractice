#include "Game/Enemies/ShieldGuardian.h"
#include <algorithm>
#include <cmath>

namespace
{
    // 방패 무사 수치 (졸개와 다른 것만 바꾼다. 거리·크기는 그림 기준)
    EnemyStats MakeGuardianStats()
    {
        EnemyStats stats;
        stats.sizeScale = 1.5f;       // 탱커라 주인공보다 확실히 크게
        stats.maxHealth = 60;         // 졸개(30)의 두 배
        stats.walkSpeed = 45.0f;      // 무거운 갑옷이라 졸개(60)보다 느리다
        stats.bodyHalfWidth = 34.0f;  // 방패 앞면까지
        stats.bodyHeight = 100.0f;
        stats.markForward = 0.0f;     // 똑바로 서 있어서 표식은 발 바로 위
        stats.markHeight = 150.0f;    // 투구 장식 끝(약 116)보다 위
        // 찌르기: 예고가 길고(읽기 쉽고) 회복도 길다(반격 기회). 칼끝이 졸개 손톱보다 멀리 간다.
        stats.attackRangeX = 100.0f;
        stats.windupTime = 0.7f;
        stats.strikeTime = 0.15f;
        stats.recoverTime = 0.8f;
        stats.attackCooldown = 1.2f;
        stats.attackReach = 110.0f;
        stats.attackBack = 10.0f;
        stats.attackHeight = 85.0f;
        // 가까이 오면 방패를 앞세우고 다가온다. 등 뒤로 돌아가면 0.6초 동안은 못 돌아본다.
        stats.chaseRange = 300.0f;
        stats.turnDelay = 0.6f;
        return stats;
    }

    constexpr float GuardBreakTime = 1.2f;         // 방패가 깨진 뒤 비틀거리는 시간 (맞는 그림 4칸을 이 동안 넘긴다)
    constexpr float GuardBreakKnockback = 260.0f;  // 깨질 때 밀려나는 속도 (약 19px)
    constexpr float BlockSoundVolume = 0.8f;
    constexpr float GuardBreakSoundVolume = 0.9f;

    // 막기 그림 (ink_guardian_block.png 4칸): 0 방패 들기, 1 불꽃 튐, 2·3 버티기. 이 시간 동안 한 번 넘긴다.
    constexpr float BlockAnimTime = 0.32f;
    constexpr int BlockFrames = 4;
}

ShieldGuardian::ShieldGuardian(const EnemyResources& resources)
    : Enemy(resources, resources.guardian, MakeGuardianStats())
{
}

void ShieldGuardian::Update(float deltaTime, float targetX, float targetY)
{
    Enemy::Update(deltaTime, targetX, targetY);  // 걷기·공격·맞기는 부모가 그대로
    guardBreakTime = std::max(0.0f, guardBreakTime - deltaTime);
    blockTime = std::max(0.0f, blockTime - deltaTime);
    braced = BlocksAttackFrom(targetX) && std::abs(targetY - feetY) <= 60 &&
             std::abs(targetX - feetX) <= stats.attackRangeX * GetScale() * 0.8f;
}

bool ShieldGuardian::BlocksAttackFrom(float attackerX) const
{
    if (IsDead() || guardBreakTime > 0.0f || GetState() == State::Recover)
    {
        return false;  // 방패가 깨졌거나 내리고 있다
    }
    // 바라보는 쪽에서 왔으면 막는다.
    return facingLeft ? attackerX < feetX : attackerX > feetX;
}

bool ShieldGuardian::BlockHit(int hit, float attackerX)
{
    blockTime = BlockAnimTime;
    PlaySound(resources.blockSound, BlockSoundVolume);

    // 3타째(hit = 2)는 방패를 깬다. 1·2타와 쿠나이(0)는 막기만 하고 공격도 끊기지 않는다.
    if (hit < 2)
    {
        return false;
    }
    blockTime = 0.0f;  // 깨지면 막기 그림 대신 비틀거리는 그림
    guardBreakTime = GuardBreakTime;
    PlaySound(resources.guardBreakSound, GuardBreakSoundVolume);
    Stagger(GuardBreakTime, GuardBreakKnockback, attackerX);
    return true;
}

bool ShieldGuardian::GetOverrideFrame(const Texture*& texture, UvRect& uv) const
{
    // 걷거나 서 있을 때만 막기 그림을 쓴다. 찌르기 예고 중에 막았으면 예고 자세를 그대로 보여 준다.
    if ((!braced && blockTime <= 0.0f) || GetState() != State::Patrol || IsStaggered())
    {
        return false;
    }
    const float progress = 1.0f - blockTime / BlockAnimTime;  // 0 → 1
    const int frame = std::min(BlockFrames - 1, static_cast<int>(progress * BlockFrames));
    texture = &sprites.block;
    uv = UvRect{static_cast<float>(frame) / BlockFrames, 0.0f, 1.0f / BlockFrames, 1.0f};
    return true;
}
