#pragma once
#include <vector>
#include "Game/Kunai.h"

// 관통 쿠나이: 박히지 않고 적을 뚫고 지나가며, 뚫은 적마다 피해·표식 1개·섬광.
// 벽에 닿으면 박혀서 돌진 목표가 된다 (돌진하면 뚫은 적들을 지나 벽까지 간다).
class PiercingKunai : public Kunai
{
public:
    using Kunai::Kunai;  // 부모 생성자를 그대로 쓴다

protected:
    bool OnHitEnemy(Enemy& enemy, float hitX, float hitY) override;
    bool PassesShield() const override { return true; }  // ★ 방패를 뚫는다
    void UpdateEffects(float deltaTime) override;
    void DrawEffects(SpriteRenderer& spriteRenderer) const override;
    const Texture& GetSprite() const override { return resources.piercing; }
    TrailStyle GetTrailStyle() const override;

private:
    struct Impact
    {
        float x, y;      // 섬광 가운데 (칼끝이 적 몸에 들어간 점)
        float rotation;  // 날아가던 방향
        float age;
    };
    // 이미 뚫은 적. 칼끝이 적 몸을 지나는 동안 검사점마다 닿으므로 같은 적을 두 번 맞히지 않게 한다.
    // "이미 뚫었나?" 비교에만 쓰고 이 주소로 적을 건드리지는 않으므로, 그사이 적이 사라져도 괜찮다.
    std::vector<const Enemy*> piercedEnemies;
    std::vector<Impact> impacts;
};
