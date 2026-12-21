#pragma once
#include <d3d11.h>
#include "Core/Audio.h"
#include "Game/Characters/CharacterBase.h"
#include "Game/Effects/DashEffects.h"
#include "Game/Effects/Dust.h"
#include "Game/Kunai/Kunai.h"  // KunaiKind (enum은 이름만 미리 적어 둘 수 없어서 헤더를 가져온다)
#include "Graphics/SpriteAnimation.h"
#include "Graphics/Texture.h"

class Enemy;
class Input;
class SpriteRenderer;
class StaminaBar;

// 주인공. 입력을 받아 움직이고, 지금 동작(State)에 맞는 칸을 그린다.
// 발 위치·방향·충돌·중력은 CharacterBase에 있다.
class Player : public CharacterBase
{
public:
    void SetAwakened(bool active) { awakened = active; }
    bool IsAwakened() const { return awakened; }
    float FoxTailOpacity() const;
    bool IsRunning() const { return state == State::Run || state == State::Dash; }
    // 스프라이트 시트와 효과음을 불러온다. 그림을 못 불러오면 false.
    // 소리는 못 불러와도 계속한다 (그 소리만 안 난다). audio는 Player보다 오래 살아 있어야 한다.
    bool Initialize(ID3D11Device* device, Audio& audio);

    // 왼쪽 클릭 베기(3연타), 오른쪽 클릭 던지기, R 돌진, Shift 회피, 숫자키 쿠나이 고르기.
    void Update(const Input& input, float deltaTime, Kunai& kunai, StaminaBar& stamina);

    bool TakeDamage(float damage, float attackerX);
    float GetHealthRatio() const;
    bool IsDead() const;
    void RecoverAwakeningHealth();
    void RestoreHealth() { if (!IsDead()) health = maxHealth; }
    void ResetSession();
    bool DeathFinished() const;
    // 쿠나이를 놓는 순간의 던지기 요청. 쿠나이는 Game이 종류에 맞게 새로 만들어 던진다.
    // (Player가 직접 바꾸면 Update 도중에 자기가 들고 있는 Kunai&를 지워 버릴 수 있다)
    struct ThrowRequest
    {
        float startX = 0.0f;
        float startY = 0.0f;
        float directionX = 0.0f;
        float directionY = 0.0f;
        KunaiKind kind = KunaiKind::Normal;
        bool dashOnStick = false;
        bool awakened = false;
    };
    // 이번 프레임에 쿠나이를 놓았으면 요청을 담고 true를 한 번만 돌려준다.
    bool ConsumeThrow(ThrowRequest& request)
    {
        if (!throwPending)
        {
            return false;
        }
        throwPending = false;
        request = pendingThrow;
        return true;
    }
    KunaiKind GetSelectedKunai() const { return selectedKunai; }

    // 문: 땅에 서 있거나 걷는 중에만 들어갈 수 있다 (돌진·공격·회피 중엔 안 됨).
    bool CanUseDoor() const { return IsOnGround() && (state == State::Idle || state == State::Run); }
    // 다른 방에 도착: 이 발 위치에 가만히 선 상태로 시작한다.
    void EnterRoom(float x, float y);
    void BeginRecoil(float sourceX);
    void DrawRecoil(SpriteRenderer& r, float flight, float landing, float rise, float breath, float bow) const;

    void Draw(SpriteRenderer& spriteRenderer) const;

    // 화면 왼쪽 위의 세계 좌표. 마우스(화면 좌표)를 세계 좌표로 바꿀 때 쓴다.
    void SetCamera(float x, float y)
    {
        cameraX = x;
        cameraY = y;
    }

    bool IsDashing() const { return state == State::Dash; }
    // 회피 중에는 적 공격에 안 맞고, 적과 몸이 부딪히지 않는다.
    bool IsDodging() const { return state == State::Dodge; }
    // 회피를 시작한 직후(완벽 회피 시간)이고 이번 회피에서 아직 완벽 회피를 안 했는지.
    bool IsInPerfectDodgeWindow() const;
    // 완벽 회피가 됐다 (Combat이 부른다). 흰 잔상·꽃잎, 회피 쿨타임 초기화.
    void OnPerfectDodge();
    // 칼이 방패에 막혔다 (Combat이 부른다). fromX(막은 적의 발 x) 반대쪽으로 튕겨 밀려난다.
    void OnAttackBlocked(float fromX);
    // 무거운 적의 몸 [left, right]과 겹치면 가까운 쪽 밖으로 비켜난다 (Combat이 부른다).
    void StepOutOf(float left, float right);

    // 칼이 맞는 칸이 된 순간의 칼 상자 (세계 좌표). hit = 몇 타인지 (0, 1, 2)
    struct AttackBox
    {
        float left = 0.0f;
        float top = 0.0f;
        float right = 0.0f;
        float bottom = 0.0f;
        int hit = 0;
        const Enemy* backAttackTarget = nullptr;
    };
    // 칼이 맞는 칸이 된 프레임에 한 번만 true. Combat이 적 몸과 겹치는지 본다.
    float TailFlare() const;
    bool ConsumeEcho(AttackBox& box, float& origin)
    {
        if (!echoPending) return false;
        echoPending = false;
        box = echoBox;
        origin = echoX;
        return true;
    }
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
    void ForgetEnemy(const Enemy* enemy);
    void BufferDashAttack();
    bool CanChain() const
    {
        return !IsDead() && state!=State::Hurt && state!=State::Dodge && state!=State::Throw &&
               (state!=State::Dash || dashArrived);
    }
    bool FindDashLanding(const Enemy& enemy,float& x,float& side) const;
    bool ConsumeExecution(float& x,float& y)
    {
        if (!executionPending) return false;
        executionPending = false;
        x = executionX;
        y = executionY;
        return true;
    }

    // 돌진이 방금 도착했으면 true를 한 번만 돌려준다. Game이 멈칫·화면 흔들림을 건다.
    bool ConsumeImpact()
    {
        const bool happened = impactPending;
        impactPending = false;
        return happened;
    }

private:
    bool awakened = false;
    void UpdateMovement(const Input& input, float deltaTime, StaminaBar& stamina);
    enum class State
    {
        Idle,
        Hurt,
        Death,
        Run,
        Throw,
        Dash,
        WallCling,
        WallJump,
        JumpSquat,  // 뛰기 전 웅크림
        Air,        // 공중 (점프, 돌진이 공중에서 끝남)
        DoubleJump, // 2단 점프
        Land,       // 착지 순간
        Attack,     // 칼 베기 3연타 중
        Dodge,      // Shift 회피 (짧게 미끄러지기, 무적)
    };

    void ChangeState(State newState);
    void StartAttackHit(const Input& input, int hit); // 왼쪽 클릭: hit번째 타(0~2)를 처음 칸부터 시작
    void UpdateAttack(const Input& input, float deltaTime, Kunai& kunai); // Attack 상태일 때 매 프레임
    void StartThrow(const Input& input, StaminaBar& stamina); // 오른쪽 클릭: 방향·목표·종류를 정하고 Throw 상태로
    void UpdateThrow(const Input& input, float deltaTime, Kunai& kunai); // Throw 상태일 때 매 프레임
    void ReleaseKunai();                             // 던지기 3번 칸에서 쿠나이를 놓음 (던지기 요청을 남김)
    bool StartDash(const Kunai& kunai);
    bool AimDashAtEnemy(const Enemy& enemy);
    const Enemy* backTarget = nullptr;
    float backTime = 0.0f;
    bool dashAttackQueued = false;
    bool executing = false, executionPending = false;
    float executionX = 0, executionY = 0;
    void UpdateDash(float deltaTime, Kunai& kunai);  // Dash 상태일 때 매 프레임
    bool TryStartDash(const Input& input, Kunai& kunai); // R 입력을 예약하고 박힌 뒤 돌진
    int GetDashFrame() const;                        // 돌진 시간에 맞는 시트 칸 (0~3)
    bool TryStartDodge(const Input& input);          // Shift를 눌렀고 쓸 수 있으면 회피 시작
    void UpdateDodge(float deltaTime);               // Dodge 상태일 때 매 프레임
    int GetJumpFrame() const;                        // 점프 상태와 속도에 맞는 시트 칸 (0~5)

    float maxHealth = 100.0f;
    float health = maxHealth;
    float invincibleTimer = 0.0f;
    float hurtDistance = 0.0f;
    float deathFallTime = 0.0f;
    bool hurtInAir = false;

    Texture foxHair;
    float hairTime = 0;
    bool PrepareFoxHair(ID3D11Device* device);
    void DrawPose(SpriteRenderer& r, const SpriteTint& tint, const Texture& sheet, const UvRect& uv,
                  float rotation = 0, float specialX = 0, float specialY = 0, float breath = 0, float bow = 0) const;
    Texture idleTexture;
    Texture hurtGroundTexture;
    Texture hurtAirTexture;
    Texture deathTexture;
    Texture runTexture;
    Texture throwTexture;
    Texture dashTexture;
    Texture jumpTexture;
    Texture attackTexture;
    Texture specialTexture;
    void DrawBody(SpriteRenderer& spriteRenderer) const;
    void DrawSpecial(SpriteRenderer& renderer, const SpriteTint& tint) const;
    Texture doubleJumpTexture;
    Texture airThrowTexture, airSlashTexture;
    Texture blinkOutTexture, blinkInTexture;
    Texture wallClingTexture, wallJumpTexture;
    enum class Strike { Combo, Air, Plunge, QuickDraw };
    Strike strike = Strike::Combo;
    bool airSlashUsed = false;
    float quickDrawTime = 0.0f;
    bool airThrow = false;
    float wallSide = 0.0f; // 오른쪽 벽 +1, 왼쪽 벽 -1
    bool wallJumpQueued = false;
    bool TouchingWall() const;
    void ClimbWall(float direction, float deltaTime);
    void StartWallJump();

    SpriteAnimation idleAnimation{4, 0.2f};
    SpriteAnimation runAnimation{8, 0.08f};
    SpriteAnimation throwAnimation{6, 0.025f, false};
    bool dashDuringWindup = false;
    // 아래 셋은 칸마다 시간이 달라서 칸은 직접 고르고(GetDashFrame 등) UV만 구한다.
    SpriteAnimation dashAnimation{4, 0.05f, false};
    SpriteAnimation jumpAnimation{6, 0.05f, false};
    SpriteAnimation doubleJumpAnimation{6, 0.05f, false};
    SpriteAnimation attackAnimation{11, 0.05f, false};

    State state = State::Idle;
    float cameraX = 0.0f;
    float cameraY = 0.0f;
    float stateTime = 0.0f;      // 지금 상태가 된 뒤 지난 시간 (점프 웅크림·착지 길이에 쓴다)

    float throwTargetX = 0.0f;   // 클릭한 순간의 마우스 위치 (쿠나이가 날아갈 곳)
    float throwTargetY = 0.0f;
    bool kunaiReleased = false;  // 이번 던지기에서 쿠나이를 이미 놓았는지
    KunaiKind selectedKunai = KunaiKind::Normal;  // 숫자키로 고른 쿠나이
    KunaiKind throwKind = KunaiKind::Normal;      // 이번 던지기에 실제로 나갈 쿠나이 (스태미나가 모자라면 기본)
    bool throwAwakened = false;
    bool throwPending = false;   // 쿠나이를 놓았는데 Game이 아직 안 가져갔는지
    ThrowRequest pendingThrow;

    int attackHit = 0;           // 지금 몇 번째 타인지 (0~2)
    int attackFrame = 0;         // 공격 시트에서 지금 보여 주는 칸 (0~10)
    float attackFrameTime = 0.0f; // 지금 칸을 보여 준 시간
    bool attackQueued = false;   // 이번 타 중에 다음 타를 미리 눌러 뒀는지
    bool slashSpawned = false;   // 이번 타의 베기 궤적을 이미 띄웠는지

    // 지금 베기 궤적을 그린다. behind면 캐릭터 뒤에 깔 부분, 아니면 앞에 그릴 부분만.
    void DrawSlash(SpriteRenderer& spriteRenderer, bool behind) const;

    // 베기 궤적 (slash_vfx.png, 가로 4 × 세로 3칸: 줄 = 타, 칸 = 시작 → 가득 → 흩어짐 → 사라짐).
    // 띄운 자리에 그대로 남아서 흐려진다. 주인공이 움직여도 따라가지 않는다.
    Texture foxCombo, foxSpecial;
    bool foxAttack = false;
    int foxSlash = -1;
    void DrawFoxAttack(SpriteRenderer& renderer, const SpriteTint& tint) const;
    void DrawFoxSlash(SpriteRenderer& renderer, bool behind) const;
    void DrawEcho(SpriteRenderer& renderer) const;
    static constexpr float EchoDelay = .085f;
    AttackBox echoBox;
    bool echoPending = false, echoLeft = false;
    float echoTime = -1, echoX = 0, echoY = 0;
    Texture slashTexture;
    bool slashActive = false;
    bool quickDrawSlash = false;
    int slashRow = 0;            // 몇 번째 타의 궤적인지 (0~2)
    float slashTime = 0.0f;      // 띄운 뒤 지난 시간
    float slashFeetX = 0.0f;     // 띄운 순간의 발 위치와 방향
    float slashFeetY = 0.0f;
    bool slashFacingLeft = false;
    bool canDoubleJump = false;  // 지금 2단 점프를 쓸 수 있는지 (땅에 닿거나 돌진이 도착하면 다시 생긴다)

    float dashStartX = 0.0f;     // 돌진을 시작한 발 위치
    float dashStartY = 0.0f;
    float dashTargetX = 0.0f;    // 돌진을 누른 순간 정한 도착 지점 (발 위치)
    float dashTargetY = 0.0f;
    float dashDuration = 0.0f;   // 출발점에서 목표까지 날아가는 데 걸리는 시간
    float dashEnemySide = 0.0f;  // 적에게 돌진할 때 적의 어느 쪽에 설지 (-1 왼쪽, +1 오른쪽). 0이면 적이 아닌 곳으로 돌진
    bool attackBoxPending = false;  // 칼 상자를 만들었는데 Combat이 아직 안 가져갔는지
    AttackBox pendingAttackBox;
    bool impactPending = false;  // 도착했는데 Game이 아직 멈칫을 안 걸었는지
    DashEffects dashEffects;     // 잔상, 빛줄기, 꽃잎
    Dust dust;                   // 발밑 먼지 (달리기 발 디딤, 점프, 착지, 돌진 출발)

    // 효과음
    Audio* audio = nullptr;
    Audio::SoundId throwSound = Audio::InvalidSound;
    Audio::SoundId hurtSound = Audio::InvalidSound;
    Audio::SoundId deathSound = Audio::InvalidSound;
    Audio::SoundId slashSounds[3] = {Audio::InvalidSound, Audio::InvalidSound, Audio::InvalidSound};
    // 발소리 3개를 돌아가며 튼다 (덜 기계적으로 들리게)
    Audio::SoundId footstepSounds[3] = {Audio::InvalidSound, Audio::InvalidSound, Audio::InvalidSound};
    int nextFootstep = 0;
    void PlaySound(Audio::SoundId sound, float volume = 1.0f, float pitch = 1.0f);
    float dashAngle = 0.0f;      // 날아가는 칸(2·3번)을 기울일 각도 (라디안)
    float dashTime = 0.0f;       // 돌진 시작(또는 도착) 뒤 지난 시간
    bool dashArrived = false;    // 목표에 닿아 4번 칸(도착)을 보여 주는 중인지

    // 회피
    float dodgeStartX = 0.0f;       // 회피를 시작한 발 x
    float dodgeDirection = 1.0f;    // 미끄러지는 쪽 (+1 오른쪽, -1 왼쪽)
    float dodgeCooldown = 0.0f;     // 남은 쿨타임. 0이 돼야 다시 회피할 수 있다
    float recoilSpeed = 0.0f;       // 방패에 막혀 튕겨 나가는 속도 (픽셀/초, +면 오른쪽). 점점 줄어 0이 된다
    float dodgeGhostTimer = 0.0f;   // 다음 흰 잔상까지 남은 시간
    bool canAirDodge = true;        // 공중에서는 한 번만 (땅에 닿으면 다시 생긴다)
    bool perfectDodgeUsed = false;  // 이번 회피에서 완벽 회피가 이미 됐는지
};
