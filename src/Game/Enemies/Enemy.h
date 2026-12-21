#pragma once
#include <d3d11.h>
#include <algorithm>
#include <memory>
#include <vector>
#include "Core/Audio.h"
#include "Game/Characters/CharacterBase.h"
#include "Graphics/SpriteAnimation.h"
#include "Graphics/Texture.h"

class SpriteRenderer;

// 가로 4칸. 칸의 크기는 시트 높이, 발은 아래에서 16px.
struct EnemySprites
{
    Texture walk;
    Texture attack;    // 공격 4칸: 0·1 예고, 2 공격, 3 회복
    Texture hurt;      // 맞고 멈칫하는 4칸. 없는 적은 hurtFrames = 0 (걷기 그림으로 멈춘다)
    Texture dissolve;  // 쓰러질 때 먹물로 흩어지는 4칸
    Texture block;     // 방패로 막는 4칸 (방패 무사만)
    int hurtFrames = 0;
    bool facesLeft = false;  // 그림이 왼쪽을 보고 그려졌으면 true
};

// 적들이 함께 쓰는 그림과 소리. 한 번만 불러 두고 모든 적이 가리킨다.
struct EnemyResources
{
    bool Load(ID3D11Device* device, Audio& audio);  // 실패하면 false. audio는 가리키기만 한다

    EnemySprites grunt;     // 졸개 (먹물 그림자 요괴)
    EnemySprites guardian;  // 방패 무사
    EnemySprites crow;      // 먹 까마귀
    EnemySprites spitter, disciple, tiger, painter;
    EnemySprites archer, shaman, meokgwi;
    Texture arrow, arrowImpact, orb, orbBurst, idleGwi, alertGwi, explodeGwi, burstGwi;
    Texture aimLine;
    Texture summon, tigerRise, tigerFury, roar, pounce, slam, charge, wave;
    Texture painterWrath, inkstone, appear, vanish, phase, paint, stroke, blob, splash;
    bool LoadInkSprites(ID3D11Device* device, const std::wstring& folder);
    Texture ringTexture;
    Texture markTexture;
    Audio* audio = nullptr;
    Audio::SoundId hitSounds[3] = {Audio::InvalidSound, Audio::InvalidSound, Audio::InvalidSound};
    Audio::SoundId blockSound = Audio::InvalidSound;       // 방패에 막힘 (쨍)
    Audio::SoundId guardBreakSound = Audio::InvalidSound;  // 방패가 깨짐 (묵직하게)
};

// 적 종류마다 다른 수치. 거리·크기는 그림 기준이고 쓸 때 Scale × sizeScale을 곱한다.
struct EnemyStats
{
    float sizeScale = 1.0f;         // Scale에 더 곱하는 크기. 몸·공격 상자도 같이 커진다
    int maxHealth = 30;
    float walkSpeed = 60.0f;        // 순찰 속도 (픽셀/초)
    float bodyHalfWidth = 18.0f;    // 충돌 몸통 (그림 기준)
    float bodyHeight = 88.0f;
    float markForward = 10.0f;      // 표식 자리 (발 기준. 앞으로, 위로)
    float markHeight = 140.0f;
    // 공격: 주인공 발이 앞쪽 attackRangeX 안에 들어오면 예고 → 공격 → 회복
    float attackRangeX = 110.0f;
    float windupTime = 0.5f;
    float strikeTime = 0.15f;
    float recoverTime = 0.45f;
    float attackCooldown = 1.0f;
    float attackReach = 105.0f;     // 공격 상자 (발 기준. 앞으로, 뒤로, 위로)
    float attackBack = 5.0f;
    float attackHeight = 90.0f;
    // 쫓아오기: 0이면 순찰만 한다. 주인공이 이 거리 안이면 그쪽으로 걸어온다
    float chaseRange = 0.0f;
    // 주인공이 등 뒤에 있을 때 돌아보기까지 걸리는 시간. 0이면 바로 돌아본다
    float turnDelay = 0.0f;
};

// 먹물 그림자 요괴(졸개). 발판 위를 좌우로 순찰한다.
// 벽에 막히거나 발 앞이 낭떠러지면 뒤돈다.
// 다른 적은 이 클래스를 물려받아 수치·그림을 바꾸고, 필요한 부분만 덮어쓴다.
class Enemy : public CharacterBase
{
public:
    // 졸개. resources는 적보다 오래 살아 있어야 한다 (Game이 적 목록보다 먼저 만든다).
    explicit Enemy(const EnemyResources& resources)
        : Enemy(resources, resources.grunt, EnemyStats{})
    {
    }
    // 자식을 Enemy* 목록(unique_ptr<Enemy>)에서 지우므로 virtual
    virtual ~Enemy() = default;

    // targetX/Y = 주인공 발. 가까이 앞에 있으면 공격을 시작한다.
    virtual void Update(float deltaTime, float targetX, float targetY);
    virtual void Draw(SpriteRenderer& spriteRenderer) const;
    void DrawGruntRise(SpriteRenderer& renderer, const Texture& sheet, int frame) const;
    virtual void DrawEntrance(SpriteRenderer& renderer, float) const { Draw(renderer); }

    // 방패: attackerX 쪽에서 온 공격을 막는지. 졸개는 막지 못한다.
    virtual bool BlocksAttackFrom(float /*attackerX*/) const { return false; }
    // 막았다. hit = 칼 몇 타인지 (0, 1, 2. 쿠나이는 0). 방패가 깨졌으면 true
    virtual bool BlockHit(int /*hit*/, float /*attackerX*/) { return false; }
    // 무거운 적은 주인공과 부딪혀도 밀리지 않는다 (주인공이 비켜난다).
    virtual bool PushesPlayer() const { return IsHeavy(); }
    virtual bool IsHeavy() const { return false; }

    void AddMark();  // 매화 표식 하나 쌓기 (최대 3). 쿠나이가 박힐 때 부른다
    int GetMarkCount() const {return markCount;}

    // 할퀴기가 맞는 순간 한 번 생기는 공격 상자. Combat이 가져가서 주인공 몸과 겹치는지 본다.
    struct AttackBox
    {
        float left = 0.0f;
        float top = 0.0f;
        float right = 0.0f;
        float bottom = 0.0f;
        float damage = 10.f;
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
    // 칼에 맞았다. hit = 몇 타인지 (0~2), attackerX = 때린 쪽 발 x (반대쪽으로 밀려난다).
    // 쌓인 매화 표식이 터진다. 터진 수(0~3)를 돌려준다 (빛·멈칫·흔들림은 Combat이 건다).
    int TakeHit(int hit, float attackerX, bool backAttack = false);
    bool NeedsFooting() const { return UsesGravity() && IsOnGround(); }
    void DelayTurn(float duration) { turnLock = duration; }

    bool IsDead() const { return health <=0; }
    bool IsAttacking() const { return state != State::Patrol; }
    float HealthRatio() const { return std::max(0, health) / static_cast<float>(stats.maxHealth); }
    virtual bool IsDamageLocked() const { return false; }
    virtual bool IsBoss() const { return false; }
    bool CanExecute() const { return !IsBoss() && !IsDead() && !IsDamageLocked() && HealthRatio() <= .30f; }
    bool ExecuteFrom(float x);
    bool IsGone() const { return IsDead() && dissolveAnimation.IsFinished(); }

    // 쿠나이·폭발처럼 칼이 아닌 것에 맞았다. 표식은 평타로만 터지므로 그대로 둔다.
    enum class DamageSource { Player, EnemyExplosion };
    void TakeDamage(int damage, float attackerX, DamageSource source = DamageSource::Player);
    int ConsumePlayerHits(bool& killed)
    {
        const int hits = pendingHits;
        killed = pendingKill;
        pendingKill = false;
        pendingHits = 0;
        return hits;
    }

protected:
    virtual int DamageTaken(int damage, int /*hp*/) const { return damage; }
    void DrawCue(SpriteRenderer& renderer, Cue cue, float x, float y, float w, float h,
                 float rotation = 0, bool flip = false) const;
    Enemy(const EnemyResources& resources, const EnemySprites& sprites, const EnemyStats& stats);

    // 자식이 읽는 상태
    enum class State
    {
        Patrol,
        Windup,
        Strike,
        Recover,
    };
    State GetState() const { return state; }
    // 이 적을 그리는 배율 = 주인공 배율 × 종류별 크기. 그림 기준 거리에 곱한다.
    float GetScale() const { return Scale * stats.sizeScale; }
    bool IsStaggered() const { return staggerTime > 0.0f; }
    // 맞은 것처럼 멈칫하고 밀려난다 (공격도 끊긴다). 방패가 깨질 때 자식이 더 길게 건다.
    void Stagger(float time, float knockback, float attackerX);
    // 자식이 특별한 그림(방패 무사의 막기 등)을 그리고 싶으면 true를 돌려주고 그림·칸을 채운다.
    virtual bool DrawCustomBody(SpriteRenderer&, const SpriteTint&) const { return false; }
    virtual bool GetOverrideFrame(const Texture*& /*texture*/, UvRect& /*uv*/) const { return false; }

    // 움직임 바꾸기. 기본은 순찰·할퀴기 (졸개·방패 무사)
    virtual void UpdateBehavior(float deltaTime, float targetX, float targetY);
    virtual bool UsesGravity() const { return true; }  // 나는 적은 false로 덮어쓴다

    // 자식이 상태를 직접 돌릴 때 쓰는 도구 (state 같은 변수는 private라 자식이 못 만진다)
    void ChangeState(State newState) { state = newState; stateTime = 0.0f; }
    float GetStateTime() const { return stateTime; }
    bool IsAttackReady() const { return attackCooldown <= 0.0f; }
    void StartAttackCooldown() { attackCooldown = stats.attackCooldown; }
    void SetAttackBox(const AttackBox& box) { pendingAttackBox = box; attackBoxPending = true; }
    void BeginDissolve() { health = 0; }
    void AnimateWalk(float deltaTime) { walkAnimation.Update(deltaTime); }  // 걷기(날기) 그림 넘기기

    void PlaySound(Audio::SoundId sound, float volume) const;

    const EnemyResources& resources;
    const EnemySprites& sprites;
    const EnemyStats stats;

private:
    void ApplyDamage(int damage, DamageSource source);
    int pendingHits = 0;
    bool pendingKill = false;
    void UpdateMarks(float deltaTime);  // 표식 남은 시간 줄이기, 맥박 시계 돌리기

    SpriteAnimation walkAnimation{4, 0.15f};

    int markCount = 0; // 표식 수
    float markTime = 0.0f;  // 표식이 사라지기까지 남은 시간 (초)
    float markPulseTime = 0.0f;  // 표식 3개가 찬 뒤 흐른 시간. 진분홍 맥박에 쓴다

    // 맞았을 때
    int nextHitSound = 0;           // 맞을 때마다 1 → 2 → 3 차례로 바꿔 튼다
    float flashTime = 0.0f;         // 흰색 번쩍임이 남은 시간
    float staggerTime = 0.0f;       // 멈칫(걷지 못함)이 남은 시간
    float knockbackSpeed = 0.0f;    // 밀려나는 속도 (픽셀/초, +면 오른쪽). 점점 줄어 0이 된다
    float staggerLength = 0.0f;     // 이번 멈칫의 전체 길이 (맞는 그림 칸을 고를 때 쓴다)
    int health = 0;                 // 생성자에서 stats.maxHealth로 채운다
    SpriteAnimation dissolveAnimation{4, 0.1f, false};

    // 공격: 순찰 → 예고 → 할퀴기 → 회복 → 순찰
    void UpdatePatrol(float deltaTime, float targetX, float targetY);
    // 쫓아오기 (stats.chaseRange > 0인 적). 주인공 쪽으로 걷는다. 등 뒤면 turnDelay 뒤에 돌아본다
    void UpdateChase(float deltaTime, float targetX);
    float turnTime = 0.0f;  // 주인공이 등 뒤에 있은 시간
    float turnLock = 0.0f;
    void UpdateAttack(float deltaTime);

    State state = State::Patrol;
    float stateTime = 0.0f;       // 지금 상태에 들어온 뒤 흐른 시간
    float attackCooldown = 0.0f;  // 0이 될 때까지 다시 공격하지 않는다
    bool attackBoxPending = false;
    AttackBox pendingAttackBox;

    void ReactToHit(int hit, float attackerX);  // 흰 번쩍·피격음·멈칫·밀림 (맞으면 늘 하는 것)
};
// 스테이지의 적 전부. 쿠나이가 적을 가리키므로 주소가 바뀌지 않게 unique_ptr로 둔다.
using EnemyList = std::vector<std::unique_ptr<Enemy>>;
