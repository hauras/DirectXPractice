#pragma once
#include <d3d11.h>
#include <memory>
#include <vector>
#include "Core/Audio.h"
#include "Game/CharacterBase.h"
#include "Graphics/SpriteAnimation.h"
#include "Graphics/Texture.h"

class SpriteRenderer;

// 같은 종류의 적이 함께 쓰는 그림과 소리. 한 번만 불러 두고 모든 적이 가리킨다.
// (적마다 따로 불러오면 적 수만큼 같은 그림·소리가 메모리에 쌓인다.)
struct EnemyResources
{
    bool Load(ID3D11Device* device, Audio& audio);  // 실패하면 false. audio는 가리키기만 한다

    Texture walkTexture;
    Texture attackTexture;    // 할퀴기 4칸: 0·1 예고(팔을 뒤로), 2 휘두름, 3 회복
    Texture ringTexture;      // 예고 원 (fx_ring.png, 흰 고리. 빨갛게 칠해 쓴다)
    Texture dissolveTexture;  // 쓰러질 때 먹물로 흩어지는 4칸 (192칸, 걷기와 같은 기준점)
    Texture markTexture;
    Audio* audio = nullptr;
    Audio::SoundId hitSounds[3] = {Audio::InvalidSound, Audio::InvalidSound, Audio::InvalidSound};
};

// 먹물 그림자 요괴(졸개). 발판 위를 좌우로 순찰한다.
// 벽에 막히거나 발 앞이 낭떠러지면 뒤돈다.
class Enemy : public CharacterBase
{
public:
    // 요괴는 처음에 왼쪽(주인공 쪽)을 본다. 몸통은 주인공보다 조금 작다.
    // resources는 적보다 오래 살아 있어야 한다 (Game이 적 목록보다 먼저 만든다).
    explicit Enemy(const EnemyResources& resources)
        : resources(resources)
    {
        facingLeft = true;
        bodyHalfWidth = 18.0f;
        bodyHeight = 88.0f;
    }

    // targetX/Y = 주인공 발. 가까이 앞에 있으면 공격을 시작한다.
    void Update(float deltaTime, float targetX, float targetY);
    void Draw(SpriteRenderer& spriteRenderer) const;

    void AddMark();  // 매화 표식 하나 쌓기 (최대 3). 쿠나이가 박힐 때 부른다
    int GetMarkCount() const {return markCount;}

    // 할퀴기가 맞는 순간 한 번 생기는 공격 상자. Combat이 가져가서 주인공 몸과 겹치는지 본다.
    struct AttackBox
    {
        float left = 0.0f;
        float top = 0.0f;
        float right = 0.0f;
        float bottom = 0.0f;
    };
    bool ConsumeAttackBox(AttackBox& box)
    {
        if (!attackBoxPending)
        {
            return false;
        }
        attackBoxPending = false;
        box = pendingAttackBox;
        return true;
    }

    bool Overlaps(float left, float top, float right, float bottom) const;
    void PushOutOf(float left, float top, float right, float bottom);
    // 칼에 맞았다. hit = 몇 타인지 (0, 1, 2). attackerX = 때린 쪽 발 x (그 반대쪽으로 밀려난다)
    // 흰색으로 번쩍이고, 피격음을 내고, 잠깐 멈칫하며 밀려난다. 3타는 크게 밀린다.
    // 평타(1·2·3타 아무거나)에 맞으면 쌓인 매화 표식이 터진다. 터진 표식 수(0~3)를 돌려준다.
    // 터지는 빛(PlumBurst)·멈칫·흔들림은 Combat이 이 수를 보고 건다.
    int TakeHit(int hit, float attackerX);

    static constexpr int MaxHealth = 30;
    bool IsDead() const { return health <=0; }
    bool IsGone() const { return IsDead() && dissolveAnimation.IsFinished(); }

    // 쿠나이·폭발처럼 칼이 아닌 것에 맞았다. 표식은 터뜨리지 않는다 (표식은 평타로만 터진다).
    void TakeDamage(int damage, float attackerX);
private:
    void UpdateMarks(float deltaTime);  // 표식 남은 시간 줄이기, 맥박 시계 돌리기

    const EnemyResources& resources;
    SpriteAnimation walkAnimation{4, 0.15f};  // 주인공 달리기(0.08)보다 느릿하게

    int markCount = 0; // 표식 수
    float markTime = 0.0f;  // 표식이 사라지기까지 남은 시간 (초)
    float markPulseTime = 0.0f;  // 표식 3개가 찬 뒤 흐른 시간. 진분홍 맥박에 쓴다

    // 맞았을 때
    int nextHitSound = 0;           // 맞을 때마다 1 → 2 → 3 차례로 바꿔 튼다
    float flashTime = 0.0f;         // 흰색 번쩍임이 남은 시간
    float staggerTime = 0.0f;       // 멈칫(걷지 못함)이 남은 시간
    float knockbackSpeed = 0.0f;    // 밀려나는 속도 (픽셀/초, +면 오른쪽). 점점 줄어 0이 된다
    int health = MaxHealth;
    SpriteAnimation dissolveAnimation{4, 0.1f, false};

    // 공격: 순찰 → 예고(빨간 원이 줄어든다) → 할퀴기 → 회복 → 순찰
    enum class State
    {
        Patrol,
        Windup,
        Strike,
        Recover,
    };
    void UpdatePatrol(float deltaTime, float targetX, float targetY);
    void UpdateAttack(float deltaTime);
    void DrawWarningRing(SpriteRenderer& spriteRenderer) const;

    State state = State::Patrol;
    float stateTime = 0.0f;       // 지금 상태에 들어온 뒤 흐른 시간
    float attackCooldown = 0.0f;  // 0이 될 때까지 다시 공격하지 않는다
    bool attackBoxPending = false;
    AttackBox pendingAttackBox;

    void ReactToHit(int hit, float attackerX);  // 흰 번쩍·피격음·멈칫·밀림·공격 끊기 (맞으면 늘 하는 것)
};
// 스테이지에 있는 적 전부. 적은 복사할 수 없는 그림 참조를 갖고 있고, 쿠나이가 적을 가리키므로
// 목록이 커져도 주소가 바뀌지 않게 unique_ptr로 하나씩 따로 만든다.
using EnemyList = std::vector<std::unique_ptr<Enemy>>;
