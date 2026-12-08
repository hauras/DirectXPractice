#pragma once
#include <d3d11.h>
#include "Game/DashEffects.h"
#include "Graphics/SpriteAnimation.h"
#include "Graphics/Texture.h"

class Input;
class Kunai;
class SpriteRenderer;

// 주인공. 발 위치, 바라보는 방향, 지금 동작을 들고 있다.
// 입력을 받아 움직이고, 지금 동작에 맞는 스프라이트 프레임을 그린다.
class Player
{
public:
    Player() = default;

    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    // 스프라이트 시트를 불러온다. 실패하면 false.
    bool Initialize(ID3D11Device* device);

    // 입력으로 이동한다. 왼쪽 클릭은 kunai 던지기, R 키는 kunai 쪽으로 돌진이다.
    void Update(const Input& input, float deltaTime, Kunai& kunai);
    void Draw(SpriteRenderer& spriteRenderer) const;

    void SetFeetPosition(float x, float y)
    {
        feetX = x;
        feetY = y;
    }

    // 돌진이 방금 도착했으면 true를 한 번만 돌려준다. main이 멈칫·화면 흔들림을 건다.
    bool ConsumeImpact()
    {
        const bool happened = impactPending;
        impactPending = false;
        return happened;
    }

private:
    // 동작이 늘어나면(공중, 피격 등) 여기에 추가한다.
    enum class State
    {
        Idle,
        Run,
        Throw,
        Dash,
        JumpSquat,  // 뛰기 전 웅크림
        Air,        // 공중 (점프, 돌진이 공중에서 끝남)
        Land,       // 착지 순간
    };

    void ChangeState(State newState);
    void StartThrow(const Input& input);             // 왼쪽 클릭: 방향과 목표를 정하고 Throw 상태로
    void UpdateThrow(const Input& input, float deltaTime, Kunai& kunai); // Throw 상태일 때 매 프레임
    void ReleaseKunai(Kunai& kunai);                 // 던지기 3번 칸에서 쿠나이를 놓음
    void StartDash(const Kunai& kunai);              // R 키: 지금 쿠나이 위치를 목표로 Dash 상태로
    void UpdateDash(float deltaTime, Kunai& kunai);  // Dash 상태일 때 매 프레임
    void ApplyGravity(float deltaTime);              // 공중에 있으면 떨어뜨린다
    bool TryStartDash(const Input& input, Kunai& kunai); // R 키를 눌렀고 쿠나이가 있으면 멈추고 돌진
    int GetDashFrame() const;                        // 돌진 시간에 맞는 시트 칸 (0~3)
    int GetJumpFrame() const;                        // 점프 상태와 속도에 맞는 시트 칸 (0~5)
    bool IsOnGround() const;                         // 발이 바닥에 닿아 있고 위로 뛰는 중이 아님

    Texture idleTexture;
    Texture runTexture;
    Texture throwTexture;
    Texture dashTexture;
    Texture jumpTexture;

    SpriteAnimation idleAnimation{4, 0.2f};   // PLAN.md "1. 대기"
    SpriteAnimation runAnimation{8, 0.08f};   // PLAN.md "2. 달리기"
    SpriteAnimation throwAnimation{5, 0.06f, false};  // PLAN.md "3. 던지기", 반복 안 함
    // PLAN.md "4. 돌진 베기". 칸마다 시간이 달라서 Update()는 안 쓰고,
    // GetDashFrame()이 고른 칸의 UV만 이걸로 구한다.
    SpriteAnimation dashAnimation{4, 0.05f, false};
    // PLAN.md "5. 점프·공중". 돌진처럼 칸은 GetJumpFrame()이 고르고 UV만 이걸로 구한다.
    SpriteAnimation jumpAnimation{6, 0.05f, false};

    State state = State::Idle;
    float feetX = 0.0f;
    float feetY = 0.0f;
    bool facingLeft = false;
    float stateTime = 0.0f;      // 지금 상태가 된 뒤 지난 시간 (점프 웅크림·착지 길이에 쓴다)

    float throwTargetX = 0.0f;   // 클릭한 순간의 마우스 위치 (쿠나이가 날아갈 곳)
    float throwTargetY = 0.0f;
    bool kunaiReleased = false;  // 이번 던지기에서 쿠나이를 이미 놓았는지

    float dashStartX = 0.0f;     // 돌진을 시작한 발 위치
    float dashStartY = 0.0f;
    float dashTargetX = 0.0f;    // 돌진을 누른 순간 정한 도착 지점 (발 위치)
    float dashTargetY = 0.0f;
    float dashDuration = 0.0f;   // 출발점에서 목표까지 날아가는 데 걸리는 시간
    bool impactPending = false;  // 도착했는데 main이 아직 멈칫을 안 걸었는지
    DashEffects dashEffects;     // 잔상, 빛줄기, 꽃잎
    float dashAngle = 0.0f;      // 날아가는 칸(2·3번)을 기울일 각도 (라디안)
    float dashTime = 0.0f;       // 돌진 시작(또는 도착) 뒤 지난 시간
    bool dashArrived = false;    // 목표에 닿아 4번 칸(도착)을 보여 주는 중인지
    float velocityY = 0.0f;      // 떨어지는 속도 (초당 픽셀, 아래가 +)
};
