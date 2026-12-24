#include "Game/Combat.h"
#include <algorithm>
#include "Game/Kunai/Kunai.h"
#include "Game/Characters/Player.h"
#include "Game/Effects/PlumBurst.h"
#include "Game/UI/StaminaBar.h"

namespace
{
    // 칼이 적에게 맞은 순간 (타 = 0, 1, 2). 1·2타는 살짝 멈칫만, 3타는 더 길게 멈추고 약하게 흔든다.
    constexpr float AttackHitStop[3] = {0.03f, 0.03f, 0.06f};
    constexpr float AttackShake[3] = {0.0f, 0.0f, 0.07f};  // 흔들림 시간. Game의 ShakeTime보다 짧을수록 약하게 시작한다

    // 평타로 매화 표식을 터뜨렸을 때 (터진 표식 수 = 칸 번호, 0칸은 안 씀).
    // 흔들림 세기는 남은 시간 / ShakeTime(0.12)에 비례하므로, 그보다 길면 처음 흔들림이 더 크다.
    constexpr float BurstHitStop[4] = {0.0f, 0.07f, 0.10f, 0.16f};
    constexpr float BurstShake[4] = {0.0f, 0.12f, 0.18f, 0.30f};  // 약 4px, 6px, 10px로 시작

    // 스태미나가 차는 양 (최대 100). 가만히 있으면 안 차고, 잘 싸워야 찬다.
    constexpr float StaminaPerHit = 4.0f;    // 평타가 맞을 때마다 (적 하나마다)
    constexpr float StaminaPerMark = 12.0f;  // 터뜨린 표식 1개마다 (3개면 36)

    // 칼이 방패에 막혔을 때 / 3타로 방패를 깼을 때
    constexpr float BlockHitStop = 0.05f;      // 막힌 손맛 ("탁" 걸린 느낌)
    constexpr float GuardBreakHitStop = 0.12f;
    constexpr float GuardBreakShake = 0.15f;

    // 표식이 터지는 자리: 적 몸 가운데쯤 (몸 높이의 55% 위)
    constexpr float BurstHeightRatio = 0.55f;

    // 적 공격에 실제로 피해를 입었을 때의 멈춤·흔들림 시간. 무적 중이거나 회피했으면 걸지 않는다.
    constexpr float PlayerHurtHitStop = 0.05f;
    constexpr float PlayerHurtShake = 0.2f;

    // 완벽 회피: 스태미나를 크게 채운다. 피한 순간을 강조하려고 아주 짧게 멈춘다 (슬로모션은 Game이 건다).
    constexpr float StaminaPerPerfectDodge = 25.0f;
    constexpr float PerfectDodgeHitStop = 0.04f;

    // 폭화 쿠나이가 터질 때 (맞는 순간 피해는 ExplosiveKunai.cpp)
    constexpr float ExplosionRadius = 110.0f;  // 터진 자리에서 이 거리 안에 몸이 걸친 적이 맞는다
    constexpr int ExplosionDamage = 12;
    constexpr int ExplosionBurstSize = 2;      // 매화 빛 크기 (표식 2개 터질 때와 같은 크기)
    constexpr float ExplosionHitStop = 0.06f;
    constexpr float ExplosionShake = 0.18f;
}

namespace Combat
{
    void PushEnemiesOutOfPlayer(Player& player, EnemyList& enemies)
    {
        // 회피 중에도 밀지 않는다: 적을 뚫고 뒤로 빠져나갈 수 있어야 한다.
        if (player.IsDashing() || player.IsDodging())
        {
            return;
        }
        const float left = player.GetFeetX() - player.GetBodyHalfWidth();
        const float right = player.GetFeetX() + player.GetBodyHalfWidth();
        const float top = player.GetFeetY() - player.GetBodyHeight();
        const float bottom = player.GetFeetY();
        for (const std::unique_ptr<Enemy>& enemy : enemies)
        {
            if (!enemy->IsHeavy())
            {
                enemy->PushOutOf(left, top, right, bottom);
                continue;
            }
            // 무거운 적: 겹쳤으면 주인공을 적 몸 밖으로 옮긴다.
            if (enemy->PushesPlayer() && enemy->Overlaps(left, top, right, bottom))
            {
                player.StepOutOf(enemy->GetFeetX() - enemy->GetBodyHalfWidth(),
                                 enemy->GetFeetX() + enemy->GetBodyHalfWidth());
            }
        }
    }

    HitFeedback ResolvePlayerAttack(Player& player, EnemyList& enemies,
                                    PlumBurst& plumBurst, StaminaBar& stamina)
    {
        HitFeedback feedback;
        Player::AttackBox box;
        float origin = 0;
        if (player.ConsumeEcho(box, origin))
        {
            for (const auto& enemy : enemies)
            {
                if (enemy->IsDamageLocked() || !enemy->Overlaps(box.left, box.top, box.right, box.bottom) || enemy->BlocksAttackFrom(origin))
                    continue;
                enemy->TakeDamage(8, origin);
                plumBurst.Spawn(enemy->GetFeetX(), enemy->GetFeetY()-enemy->GetBodyHeight()*.5f, 1);
                feedback.shake = .055f;
                feedback.hitStop = .02f;
            }
        }
        if (!player.ConsumeAttackBox(box))
        {
            return feedback;
        }

        for (const std::unique_ptr<Enemy>& enemy : enemies)
        {
            if (enemy->IsDamageLocked() || !enemy->Overlaps(box.left, box.top, box.right, box.bottom))
            {
                continue;
            }

            // 방패에 막혔다: 피해·표식·스태미나 없이 짧게 멈칫만. 3타째면 방패가 깨지며 크게 멈춘다.
            if (enemy->BlocksAttackFrom(player.GetFeetX()))
            {
                const bool broke = enemy->BlockHit(box.hit, player.GetFeetX());
                if (!broke)
                {
                    player.OnAttackBlocked(enemy->GetFeetX());  // 깨지지 않았으면 주인공이 튕겨 나간다
                }
                feedback.hitStop = std::max(feedback.hitStop, broke ? GuardBreakHitStop : BlockHitStop);
                feedback.shake = std::max(feedback.shake, broke ? GuardBreakShake : 0.0f);
                continue;
            }

            const bool behind = enemy->IsFacingLeft() ? player.GetFeetX() > enemy->GetFeetX()
                                                       : player.GetFeetX() < enemy->GetFeetX();
            const int popped = enemy->TakeHit(box.hit, player.GetFeetX(), behind && box.backAttackTarget == enemy.get());
            feedback.foxCharge += 10 + 5 * popped;
            stamina.Add(StaminaPerHit + StaminaPerMark * popped);
            feedback.hitStop = std::max(feedback.hitStop, AttackHitStop[box.hit]);
            feedback.shake = std::max(feedback.shake, AttackShake[box.hit]);

            // 표식을 터뜨렸으면 터진 수만큼 더 길게 멈추고 세게 흔든다. 3개는 확 세게.
            if (popped > 0)
            {
                feedback.hitStop = std::max(feedback.hitStop, BurstHitStop[popped]);
                feedback.shake = std::max(feedback.shake, BurstShake[popped]);
                // 빛 이펙트는 지금 하나뿐이라, 여러 적이 한 번에 터지면 마지막 적 자리에서 터진다.
                plumBurst.Spawn(enemy->GetFeetX(),
                                enemy->GetFeetY() - enemy->GetBodyHeight() * BurstHeightRatio, popped);
            }
        }
        return feedback;
    }

    HitFeedback ResolveEnemyAttacks(Player& player, EnemyList& enemies, StaminaBar& stamina)
    {
        HitFeedback feedback;
        const float left = player.GetFeetX() - player.GetBodyHalfWidth();
        const float right = player.GetFeetX() + player.GetBodyHalfWidth();
        const float top = player.GetFeetY() - player.GetBodyHeight();
        const float bottom = player.GetFeetY();

        for (const std::unique_ptr<Enemy>& enemy : enemies)
        {
            // 상자는 할퀴는 순간 한 번만 생긴다. 안 맞았어도 가져가서 지운다.
            Enemy::AttackBox box;
            if (!enemy->ConsumeAttackBox(box))
            {
                continue;
            }
            // 돌진 중에는 안 맞는다.
            if (player.IsDashing())
            {
                continue;
            }
            const bool hit = box.left <= right && box.right >= left && box.top <= bottom && box.bottom >= top;
            if (!hit)
            {
                continue;
            }
            // 회피 중에는 안 맞는다. 시작 직후에 닿았으면 완벽 회피 (한 번 회피에 한 번만).
            if (player.IsDodging())
            {
                if (player.IsInPerfectDodgeWindow())
                {
                    player.OnPerfectDodge();
                    enemy->AddMark();
                    stamina.Add(StaminaPerPerfectDodge);
                    feedback.perfectDodge = true;
                    feedback.hitStop = std::max(feedback.hitStop, PerfectDodgeHitStop);
                }
                continue;
            }
            // 여기까지 오면 맞았다.
            if (player.TakeDamage(box.damage, enemy->GetFeetX()))
            {
                feedback.hitStop = std::max(feedback.hitStop, PlayerHurtHitStop);
                feedback.shake = std::max(feedback.shake, PlayerHurtShake);
            }
        }
        return feedback;
    }

    HitFeedback ResolveKunaiExplosion(Kunai& kunai, EnemyList& enemies, PlumBurst& plumBurst)
    {
        HitFeedback feedback;
        float x = 0.0f;
        float y = 0.0f;
        if (!kunai.ConsumeExplosion(x, y))
        {
            return feedback;
        }

        return Detonate(x, y, enemies, plumBurst);
    }

    HitFeedback Detonate(float x, float y, EnemyList& enemies, PlumBurst& plumBurst)
    {
        HitFeedback feedback;
        plumBurst.Spawn(x, y, ExplosionBurstSize);
        feedback.hitStop = ExplosionHitStop;
        feedback.shake = ExplosionShake;

        // 둘레를 사각형으로 보고, 몸이 걸친 적을 모두 맞힌다.
        for (const std::unique_ptr<Enemy>& enemy : enemies)
        {
            if (enemy->Overlaps(x - ExplosionRadius, y - ExplosionRadius,
                                x + ExplosionRadius, y + ExplosionRadius))
            {
                enemy->TakeDamage(ExplosionDamage, x);  // 터진 자리 반대쪽으로 밀린다
            }
        }
        return feedback;
    }
}
