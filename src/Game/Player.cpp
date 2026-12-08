#include "Game/Player.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Game/Kunai.h"
#include "Game/World.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    constexpr float MoveSpeed = 240.0f;  // 초당 이동 픽셀
    constexpr int DashKey = 'R';         // 돌진 키
    constexpr int JumpKey = VK_SPACE;    // 점프 키

    // 점프 (PLAN.md "5. 점프·공중")
    constexpr float JumpSpeed = 800.0f;       // 뛰어오르는 순간의 위 속도. 높이 = 속도² / (2 × 중력) ≈ 160px
    constexpr float JumpSquatTime = 0.05f;    // 1번 칸(웅크림). 이 시간이 지나야 뛰어오른다
    constexpr float TakeoffShowTime = 0.08f;  // 뛰어오른 직후 2번 칸(박차고 오름)을 보여 주는 시간
    constexpr float PeakSpeedBand = 180.0f;   // 위아래 속도가 이보다 작으면 꼭대기(4번 칸)로 본다
    constexpr float LandTime = 0.08f;         // 6번 칸(착지)

    // 던지기 3번 칸에서 쿠나이가 나오는 손 위치 (발 기준). PLAN.md "3. 던지기"
    constexpr float HandOffsetX = 65.0f;  // 바라보는 쪽으로
    constexpr float HandOffsetY = -53.0f; // 위로

    // 던지기 시트에서 쿠나이를 놓는 칸 (0부터 센다. 그림의 3번 칸)
    constexpr int ThrowReleaseFrame = 2;

    // 돌진 (PLAN.md "4. 돌진 베기")
    // 거의 순간이동처럼 보이게 아주 빠르게 간다. 빈 길은 잔상과 빛줄기가 채운다.
    // (참고 GIF assets/concept/plum-dash-no-final-slash.gif: 약 570px를 0.1초에)
    constexpr float DashSpeed = 5000.0f;      // 평균 초당 픽셀. 걸리는 시간 = 거리 / 이 값
    constexpr float MinDashMoveTime = 0.05f;  // 아주 가까워도 이 시간은 걸려서 연출이 보이게
    constexpr float DashStartTime = 0.05f;    // 1번 칸(출발). 이 동안은 제자리에서 웅크린다
    constexpr float DashSwingTime = 0.05f;    // 2·3번 칸을 번갈아 보여 주는 간격
    constexpr float DashArriveTime = 0.12f;   // 4번 칸(도착)
    constexpr float KunaiToFeetY = 56.0f;     // 쿠나이 위치에 몸 가운데가 오도록 발을 이만큼 아래에 둔다
    constexpr float MinFeetY = 128.0f;        // 발이 이보다 위면 머리가 천장(y=0)을 뚫는다
    constexpr float MaxDashTilt = 1.05f;      // 날아가는 칸을 기울이는 최대 각도 (약 60도)

    // 중력
    constexpr float Gravity = 2000.0f;        // 초당 속도 증가량 (픽셀/초²)
    constexpr float MaxFallSpeed = 1200.0f;   // 너무 빨라지지 않게 막는 최대 낙하 속도

    // 스프라이트 규격 (PLAN.md "게임용 스프라이트 규격")
    constexpr float FrameSize = 192.0f;
    constexpr float PivotX = 96.0f;   // 칸 안에서 발 중심의 x
    constexpr float PivotY = 176.0f;  // 칸 안에서 발바닥의 y

    bool LoadSprite(Texture& texture, ID3D11Device* device, const wchar_t* fileName)
    {
        if (!texture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\" + fileName))
        {
            fprintf(stderr, "[Player] Failed to load %ls.\n", fileName);
            return false;
        }
        return true;
    }

    float Clamp(float value, float low, float high)
    {
        return std::max(low, std::min(value, high));
    }
}

bool Player::Initialize(ID3D11Device* device)
{
    return LoadSprite(idleTexture, device, L"hero_idle.png") &&
           LoadSprite(runTexture, device, L"hero_run.png") &&
           LoadSprite(throwTexture, device, L"hero_throw.png") &&
           LoadSprite(dashTexture, device, L"hero_dash_slash.png") &&
           LoadSprite(jumpTexture, device, L"hero_jump.png") &&
           dashEffects.Initialize(device);
}

void Player::Update(const Input& input, float deltaTime, Kunai& kunai)
{
    // 이펙트는 동작과 상관없이 계속 흐려지고 흩날린다.
    dashEffects.Update(deltaTime);

    // 던지는 동안은 이동하지 않고 던지기만 진행한다.
    if (state == State::Throw)
    {
        UpdateThrow(input, deltaTime, kunai);
        return;
    }

    // 돌진하는 동안은 입력을 받지 않고 목표까지 간다.
    if (state == State::Dash)
    {
        UpdateDash(deltaTime, kunai);
        return;
    }

    if (TryStartDash(input, kunai))
    {
        return;
    }

    float moveDirection = 0.0f;
    if (input.IsDown(VK_LEFT) || input.IsDown('A'))
    {
        moveDirection -= 1.0f;
    }
    if (input.IsDown(VK_RIGHT) || input.IsDown('D'))
    {
        moveDirection += 1.0f;
    }

    if (moveDirection < 0.0f)
    {
        facingLeft = true;
    }
    else if (moveDirection > 0.0f)
    {
        facingLeft = false;
    }

    feetX += moveDirection * MoveSpeed * deltaTime;
    // 발이 화면 밖으로 나가지 않게 막는다.
    feetX = Clamp(feetX, 0.0f, World::Width);

    // 점프했거나 벽·천장 쿠나이로 돌진했다면 공중이므로 떨어진다.
    ApplyGravity(deltaTime);
    stateTime += deltaTime;

    if (input.WasLeftClicked())
    {
        StartThrow(input);
        // 아래의 상태 전환이 방금 바꾼 Throw 상태를 덮어쓰지 않게 바로 끝낸다.
        return;
    }

    // 땅에 서 있을 때만 뛸 수 있다. 착지 칸 중에도 바로 다시 뛸 수 있다.
    const bool canJump = state == State::Idle || state == State::Run || state == State::Land;
    if (canJump && IsOnGround() && input.WasPressed(JumpKey))
    {
        ChangeState(State::JumpSquat);
        return;
    }

    const State groundState = moveDirection != 0.0f ? State::Run : State::Idle;
    switch (state)
    {
    case State::Idle:
    case State::Run:
        // 발밑이 비어 있으면(돌진·던지기가 공중에서 끝남) 떨어지는 상태로.
        ChangeState(IsOnGround() ? groundState : State::Air);
        break;
    case State::JumpSquat:
        // 웅크림이 끝나면 위로 튀어 오른다. 그다음은 중력이 알아서 꼭대기와 낙하를 만든다.
        if (stateTime >= JumpSquatTime)
        {
            velocityY = -JumpSpeed;
            ChangeState(State::Air);
        }
        break;
    case State::Air:
        if (IsOnGround())
        {
            ChangeState(State::Land);
        }
        break;
    case State::Land:
        if (stateTime >= LandTime)
        {
            ChangeState(groundState);
        }
        break;
    default:
        break;
    }

    if (state == State::Idle)
    {
        idleAnimation.Update(deltaTime);
    }
    else if (state == State::Run)
    {
        runAnimation.Update(deltaTime);
    }
}

bool Player::IsOnGround() const
{
    // 위로 튀어 오르는 순간(속도가 위쪽)은 아직 바닥 높이여도 땅에 있는 게 아니다.
    return feetY >= World::GroundY && velocityY >= 0.0f;
}

int Player::GetJumpFrame() const
{
    switch (state)
    {
    case State::JumpSquat:
        return 0;  // 1번 칸: 웅크림
    case State::Land:
        return 5;  // 6번 칸: 착지
    default:
        break;
    }

    // 공중: 지금 속도를 보고 고른다. 그래서 높이 뛰든 낮게 뛰든 그림이 맞는다.
    if (velocityY < 0.0f && stateTime < TakeoffShowTime)
    {
        return 1;  // 2번 칸: 박차고 오름 (뛰어오른 직후만)
    }
    if (velocityY < -PeakSpeedBand)
    {
        return 2;  // 3번 칸: 올라가는 중
    }
    if (velocityY <= PeakSpeedBand)
    {
        return 3;  // 4번 칸: 꼭대기
    }
    return 4;      // 5번 칸: 떨어지는 중
}

void Player::Draw(SpriteRenderer& spriteRenderer) const
{
    // 픽셀아트가 흔들리지 않게 그리는 위치는 정수 픽셀로 맞춘다.
    const float drawX = std::round(feetX - PivotX);
    const float drawY = std::round(feetY - PivotY);

    // 빛줄기와 잔상은 캐릭터 뒤에 깔린다.
    dashEffects.DrawBehind(spriteRenderer, dashTexture);

    switch (state)
    {
    case State::Idle:
        spriteRenderer.Draw(idleTexture, drawX, drawY, FrameSize, FrameSize,
                            facingLeft, idleAnimation.GetUvRect());
        break;
    case State::Run:
        spriteRenderer.Draw(runTexture, drawX, drawY, FrameSize, FrameSize,
                            facingLeft, runAnimation.GetUvRect());
        break;
    case State::Throw:
        spriteRenderer.Draw(throwTexture, drawX, drawY, FrameSize, FrameSize,
                            facingLeft, throwAnimation.GetUvRect());
        break;
    case State::Dash:
    {
        const int frame = GetDashFrame();
        // 땅을 딛는 1·4번은 똑바로, 날아가는 2·3번만 돌진 방향으로 기울인다.
        const bool flying = (frame == 1 || frame == 2);
        spriteRenderer.Draw(dashTexture, drawX, drawY, FrameSize, FrameSize,
                            facingLeft, dashAnimation.GetUvRectOf(frame),
                            flying ? dashAngle : 0.0f);
        break;
    }
    case State::JumpSquat:
    case State::Air:
    case State::Land:
        spriteRenderer.Draw(jumpTexture, drawX, drawY, FrameSize, FrameSize,
                            facingLeft, jumpAnimation.GetUvRectOf(GetJumpFrame()));
        break;
    }

    // 꽃잎은 캐릭터 앞에서 흩날린다.
    dashEffects.DrawFront(spriteRenderer);
}

void Player::ChangeState(State newState)
{
    if (newState == state)
    {
        return;
    }

    // 새 동작은 첫 프레임부터 보여 준다.
    state = newState;
    stateTime = 0.0f;
    switch (state)
    {
    case State::Idle:
        idleAnimation.Reset();
        break;
    case State::Run:
        runAnimation.Reset();
        break;
    case State::Throw:
        throwAnimation.Reset();
        break;
    case State::Dash:
        dashTime = 0.0f;
        dashArrived = false;
        break;
    case State::JumpSquat:
    case State::Air:
    case State::Land:
        // 칸은 GetJumpFrame()이 stateTime과 속도로 고르므로 따로 되돌릴 것이 없다.
        break;
    }
}

void Player::StartThrow(const Input& input)
{
    // 마우스 쪽으로 돌아선다.
    if (input.GetMouseX() < feetX)
    {
        facingLeft = true;
    }
    else
    {
        facingLeft = false;
    }

    // 쿠나이는 3번 칸에서 나가므로, 그사이 마우스가 움직여도 클릭한 곳으로 날아가게 기억해 둔다.
    throwTargetX = input.GetMouseX();
    throwTargetY = input.GetMouseY();
    kunaiReleased = false;

    ChangeState(State::Throw);
}

void Player::UpdateThrow(const Input& input, float deltaTime, Kunai& kunai)
{
    // 공중에서 던져도 떨어지게 한다.
    ApplyGravity(deltaTime);

    // 쿠나이를 놓은 뒤에는 남은 칸을 기다리지 않고 바로 돌진할 수 있다.
    if (kunaiReleased && TryStartDash(input, kunai))
    {
        return;
    }

    throwAnimation.Update(deltaTime);

    // 놓는 칸이 되면 한 번만 던진다.
    // 프레임이 느리면 한 번에 칸을 건너뛸 수 있으므로 ==가 아니라 >=로 본다.
    if (!kunaiReleased && throwAnimation.GetFrame() >= ThrowReleaseFrame)
    {
        ReleaseKunai(kunai);
        kunaiReleased = true;
    }

    // 마지막 칸까지 다 보여 줬으면 대기로 돌아간다.
    // 이동 키를 누르고 있으면 다음 프레임의 Update가 바로 달리기로 바꾼다.
    if (throwAnimation.IsFinished())
    {
        ChangeState(State::Idle);
    }
}

void Player::ReleaseKunai(Kunai& kunai)
{
    // 바라보는 쪽: 오른쪽이면 +1, 왼쪽이면 -1
    const float facing = facingLeft ? -1.0f : 1.0f;

    const float handX = feetX + HandOffsetX * facing;
    const float handY = feetY + HandOffsetY;

    // 방향 = 목표 - 출발. 길이는 Kunai::Throw가 1로 맞춘다.
    const float aimX = throwTargetX - handX;
    const float aimY = throwTargetY - handY;

    kunai.Throw(handX, handY, aimX, aimY);
}

bool Player::TryStartDash(const Input& input, Kunai& kunai)
{
    // 쿠나이가 없을 때 돌진 입력은 무시한다. (PLAN.md "돌진")
    if (!input.WasPressed(DashKey) || !kunai.IsActive())
    {
        return false;
    }
    // 날아가던 쿠나이는 그 자리에 멈춘다. 그래야 캐릭터가 가는 곳과 쿠나이가 항상 같다.
    kunai.Stop();
    StartDash(kunai);
    return true;
}

void Player::StartDash(const Kunai& kunai)
{
    // 목표는 누른 순간(=멈춘) 쿠나이 위치다.
    // 쿠나이는 몸 가운데에 오게 하고, 발이 벽·천장·바닥을 넘지 않게 자른다.
    dashTargetX = Clamp(kunai.GetX(), 0.0f, World::Width);
    dashTargetY = Clamp(kunai.GetY() + KunaiToFeetY, MinFeetY, World::GroundY);

    const float toX = dashTargetX - feetX;
    const float toY = dashTargetY - feetY;

    // 목표 쪽으로 돌아선다. 바로 위·아래로 가면 지금 방향 그대로 둔다.
    if (toX < 0.0f)
    {
        facingLeft = true;
    }
    else if (toX > 0.0f)
    {
        facingLeft = false;
    }

    // 그림은 오른쪽을 보는 수평 자세다. 왼쪽이면 좌우를 뒤집어 그리므로
    // 기울기도 뒤집힌 그림 기준으로 구한다. 화면 y가 아래로 커서 +가 시계 방향이다.
    const float angle = facingLeft ? std::atan2(-toY, -toX) : std::atan2(toY, toX);
    dashAngle = (toX == 0.0f && toY == 0.0f) ? 0.0f : Clamp(angle, -MaxDashTilt, MaxDashTilt);

    // 돌진하는 동안은 떨어지지 않으므로, 낙하 속도는 버린다.
    velocityY = 0.0f;

    // 먼 거리일수록 오래 걸리지만, 어느 거리든 0.05~0.2초 안팎으로 끝난다.
    dashStartX = feetX;
    dashStartY = feetY;
    const float distance = std::sqrt(toX * toX + toY * toY);
    dashDuration = std::max(MinDashMoveTime, distance / DashSpeed);

    // dashTime, dashArrived 초기화는 ChangeState가 한다.
    ChangeState(State::Dash);
    dashEffects.OnDashStart(feetX, feetY);
}

void Player::UpdateDash(float deltaTime, Kunai& kunai)
{
    dashTime += deltaTime;

    if (dashArrived)
    {
        // 도착 칸을 보여 주는 동안 공중이면 떨어지기 시작한다.
        ApplyGravity(deltaTime);
        if (dashTime >= DashArriveTime)
        {
            ChangeState(State::Idle);
        }
        return;
    }

    // 1번 칸(출발) 동안은 제자리에서 웅크린다. 모았다가 터지는 느낌을 준다.
    if (dashTime < DashStartTime)
    {
        return;
    }

    // 날아간 시간의 비율 (0 → 1)
    const float progress = std::min((dashTime - DashStartTime) / dashDuration, 1.0f);
    // 처음에 확 튀어 나가고 끝에서만 살짝 느려지게 한다 (ease-out).
    // 1 - (1 - p)^3 은 p=0일 때 기울기가 3이라 출발이 아주 빠르고, p=1에서 기울기가 0이다.
    const float remain = 1.0f - progress;
    const float eased = 1.0f - remain * remain * remain;

    const float previousX = feetX;
    const float previousY = feetY;
    // 출발점과 목표 사이를 비율로 정하므로, 목표를 지나칠 수 없다.
    feetX = dashStartX + (dashTargetX - dashStartX) * eased;
    feetY = dashStartY + (dashTargetY - dashStartY) * eased;

    const int frame = GetDashFrame();
    const bool flying = (frame == 1 || frame == 2);
    dashEffects.OnDashMove(previousX, previousY, feetX, feetY, facingLeft,
                           dashAnimation.GetUvRectOf(frame), flying ? dashAngle : 0.0f);

    if (progress >= 1.0f)
    {
        kunai.Remove();  // 도착하면 쿠나이 회수
        dashArrived = true;
        dashTime = 0.0f;
        impactPending = true;
        dashEffects.OnDashArrive(feetX, feetY);
    }
}

void Player::ApplyGravity(float deltaTime)
{
    // 땅에 서 있으면 아무것도 안 한다. 단, 막 뛰어오른 순간(속도가 위쪽)은 붙잡지 않는다.
    if (IsOnGround())
    {
        feetY = World::GroundY;
        velocityY = 0.0f;
        return;
    }

    velocityY = std::min(velocityY + Gravity * deltaTime, MaxFallSpeed);
    feetY += velocityY * deltaTime;

    // 바닥을 뚫고 내려가지 않게 착지시킨다.
    if (feetY >= World::GroundY)
    {
        feetY = World::GroundY;
        velocityY = 0.0f;
    }
}

int Player::GetDashFrame() const
{
    if (dashArrived)
    {
        return 3;  // 4번 칸: 도착
    }
    if (dashTime < DashStartTime)
    {
        return 0;  // 1번 칸: 출발
    }
    // 2번(앞으로 벰)과 3번(뒤로 벰)을 번갈아 보여 준다.
    const int swing = static_cast<int>((dashTime - DashStartTime) / DashSwingTime);
    return 1 + swing % 2;
}
