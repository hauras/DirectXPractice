#pragma once
#include "Game/Enemies/Enemy.h"

// 방패 무사. 졸개(Enemy)를 물려받아 수치·그림을 바꾸고, 방패만 더한다.
//
// - 앞에서 오는 칼·보통 쿠나이는 방패로 막는다 (피해 없음, 쨍 소리와 막기 그림: 방패에 불꽃이 튄다).
// - 막은 칼이 3타째면 방패가 깨진다: 한동안 비틀거리며 무방비가 된다.
// - 찌르기 뒤 숨 고르기(회복) 동안은 방패를 내리고 있어서 그대로 맞는다.
// - 돌아보는 게 느려서(turnDelay) 회피·돌진으로 등 뒤에 서면 등을 칠 수 있다.
// - 관통 쿠나이는 방패를 뚫고, 폭화 쿠나이는 방패에 박혀 터진다 (Kunai::PassesShield).
class ShieldGuardian : public Enemy
{
public:
    explicit ShieldGuardian(const EnemyResources& resources);

    void Update(float deltaTime, float targetX, float targetY) override;

    bool BlocksAttackFrom(float attackerX) const override;
    bool BlockHit(int hit, float attackerX) override;
    bool IsHeavy() const override { return true; }  // 갑옷이 무거워 밀리지 않는다

protected:
    // 막은 직후에는 걷기 그림 대신 막기 그림(4칸)을 그린다.
    bool GetOverrideFrame(const Texture*& texture, UvRect& uv) const override;

private:
    bool braced = false;
    float guardBreakTime = 0.0f;  // 방패가 깨져 내려가 있는 남은 시간
    float blockTime = 0.0f;       // 막기 그림이 남은 시간
};
