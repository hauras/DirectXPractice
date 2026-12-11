#pragma once
#include "Game/Kunai.h"

// 폭화 쿠나이: 맞으면 피해와 표식 2개. 박히고 잠깐 뒤 매화가 터져서 주변 적에게 피해 (Combat이 처리).
// 터지면 쿠나이도 사라진다. 터지기 전에 돌진하면 회수돼서 폭발은 없다.
class ExplosiveKunai : public Kunai
{
public:
    using Kunai::Kunai;  // 부모 생성자를 그대로 쓴다

    bool ConsumeExplosion(float& outX, float& outY) override;

protected:
    bool OnHitEnemy(Enemy& enemy, float hitX, float hitY) override;
    bool PassesShield() const override { return true; }  // ★ 방패에 그대로 박혀 터진다
    void UpdateStuck(float deltaTime) override;
    const Texture& GetSprite() const override { return resources.explosive; }

private:
    float fuseTime = 0.0f;  // 박힌 뒤 지난 시간. 던질 때마다 새로 만들어지니 따로 0으로 되돌릴 필요가 없다
    bool explosionPending = false;  // 터졌는데 Combat이 아직 안 가져갔는지
    float explosionX = 0.0f;
    float explosionY = 0.0f;
};
