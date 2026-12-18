#pragma once
#include "Game/Enemies/Enemy.h"  // EnemyList

class Kunai;
class Player;
class PlumBurst;
class StaminaBar;

// 주인공과 적 사이의 판정을 모아 둔 곳. Game은 순서대로 부르기만 한다.
// (판정이 한곳에 쌓이면 적·기술이 늘 때마다 그 파일이 끝없이 길어진다.)
namespace Combat
{
    // 이번 프레임의 판정이 화면에 걸어 달라는 손맛. Game이 남은 값과 비교해 큰 쪽을 쓴다.
    struct HitFeedback
    {
        float hitStop = 0.0f;  // 게임을 멈출 시간 (초)
        float shake = 0.0f;    // 화면을 흔들 시간 (초). 길수록 처음 흔들림도 크다
        int foxCharge = 0;
        bool perfectDodge = false;  // 완벽 회피가 됐다. Game이 슬로모션을 건다
    };

    // 몸끼리 서로 뚫고 지나가지 않게, 주인공과 겹친 적을 옆으로 밀어낸다.
    // 무거운 적(방패 무사)은 밀리지 않고, 거꾸로 주인공이 옆으로 비켜난다.
    // 돌진 중에는 하지 않는다 (적 너머로 날아가는 돌진이 적을 끌고 가 버린다).
    void PushEnemiesOutOfPlayer(Player& player, EnemyList& enemies);

    // 칼이 맞는 칸이 됐으면, 칼 상자와 겹치는 모든 적을 벤다 (한 번 휘두를 때 적마다 한 번).
    // 맞은 적의 표식이 터지면 빛 이펙트를 띄우고, 스태미나를 채운다.
    HitFeedback ResolvePlayerAttack(Player& player, EnemyList& enemies,
                                    PlumBurst& plumBurst, StaminaBar& stamina);

    // 적의 할퀴기 상자가 주인공 몸과 겹치는지 본다. (지금은 멈춤·흔들림만. 주인공 체력은 다음 단계)
    // 돌진·회피 중에는 맞지 않는다. 회피 시작 직후에 닿으면 완벽 회피:
    // 스태미나를 크게 채우고, 때린 적에게 표식 +1, 주인공은 큰 흰 잔상과 꽃잎.
    HitFeedback ResolveEnemyAttacks(Player& player, EnemyList& enemies, StaminaBar& stamina);

    // 폭화 쿠나이가 터졌으면 둘레의 모든 적에게 피해를 주고 매화 빛을 띄운다. 표식은 안 터뜨린다.
    HitFeedback Detonate(float x, float y, EnemyList& enemies, PlumBurst& plumBurst);
    HitFeedback ResolveKunaiExplosion(Kunai& kunai, EnemyList& enemies, PlumBurst& plumBurst);
}
