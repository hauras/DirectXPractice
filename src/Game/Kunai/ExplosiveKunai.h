#pragma once
#include "Game/Kunai/Kunai.h"

// 폭화 쿠나이: 맞으면 피해와 표식 2개. 박히고 잠깐 뒤 매화가 터져서 주변 적에게 피해 (Combat이 처리).
// 터지면 쿠나이도 사라진다. 돌진으로 회수하면 일반은 해제되고 각성은 즉시 폭발한다.
class ExplosiveKunai : public Kunai
{
public:
    using Kunai::Kunai;  // 부모 생성자를 그대로 쓴다

    void Recall() override;
    const Enemy* ExplosionSource() const override { return source; }
    void ForgetEnemy(const Enemy* enemy) override
    {
        Kunai::ForgetEnemy(enemy);
        if (source == enemy) source = nullptr;
    }
    bool ConsumeExplosion(float& outX, float& outY) override;

protected:
    bool OnHitEnemy(Enemy& enemy, float hitX, float hitY) override;
    bool PassesShield() const override { return true; }  // 방패에 박혀 터진다
    void UpdateStuck(float deltaTime) override;
    KunaiKind Kind() const override { return KunaiKind::Explosive; }

private:
    const Enemy* source = nullptr;
    float fuseTime = 0.0f;  // 박힌 뒤 지난 시간
    bool explosionPending = false;  // 터졌는데 Combat이 아직 안 가져갔는지
    float explosionX = 0.0f;
    float explosionY = 0.0f;
};
