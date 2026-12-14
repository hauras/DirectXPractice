#include "Game/Characters/Player.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Game/Enemies/Enemy.h"
#include "Game/Kunai/Kunai.h"
#include "Game/World/Level.h"
#include "Game/UI/StaminaBar.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    constexpr float MoveSpeed = 400.0f;  // 픽셀/초
    constexpr float WallClimbSpeed = 180.0f;
    constexpr float WallJumpTime = 0.18f;

    int MotionFrame(float time, float duration)
    {
        return std::min(3, static_cast<int>(4.0f * time / duration));
    }
    constexpr int DashKey = 'R';
    constexpr float BackAttackWindow = 0.30f;
    constexpr float BehindGap = 14.0f;
    constexpr int JumpKey = VK_SPACE;

    // 점프
    constexpr float JumpSpeed = 800.0f;       // 높이 = 속도² / (2 × 중력) ≈ 160px
    constexpr float JumpSquatTime = 0.05f;    // 1번 칸(웅크림)이 지나야 뛰어오른다
    constexpr float TakeoffShowTime = 0.08f;  // 2번 칸(박차고 오름)
    constexpr float PeakSpeedBand = 180.0f;   // 위아래 속도가 이보다 작으면 꼭대기(4번 칸)
    constexpr float LandTime = 0.08f;         // 6번 칸(착지)
    constexpr float DoubleJumpSpeed = 670.0f; // 높이 약 112px (첫 점프의 70%)
    constexpr float DoubleJumpTime = 0.3f;    // 6칸 × 0.05초

    constexpr float S = CharacterBase::Scale;  // 그림 기준 거리에 곱하는 배율
    // 쿠나이가 나오는 손 위치 (발 기준, 던지기 4번 칸)
    constexpr float HandOffsetX = 60.0f * S;
    constexpr float HandOffsetY = -66.0f * S;
    constexpr int ThrowReleaseFrame = 2;  // 50ms 뒤 손을 편다.

    // 돌진: 잠깐 웅크렸다가 목표에 나타난다. 빈 길은 잔상·빛줄기가 채운다.
    constexpr float DashMoveTime = 0.0f;       // 0 = 순간이동. 0.08쯤이면 날아가 보인다
    constexpr float DashStartTime = 1.0f / 60.0f;
    constexpr float DashSwingTime = 0.05f;     // 2·3번 칸을 번갈아 보여 주는 간격
    constexpr float DashArriveTime = 0.05f;
    constexpr float KunaiToFeetY = 56.0f * S;  // 쿠나이 위치에 몸 가운데가 오게 발을 내리는 거리
    constexpr float MaxDashTilt = 1.05f;       // 날아가는 칸 최대 기울기 (라디안, 약 60도)
    constexpr float DashFinishTimeout = 0.15f; // 벽에 걸려도 이 시간이 지나면 도착으로 친다

    // 회피: 방향키 쪽으로(안 누르면 뒤로) 미끄러진다. 하는 동안 무적
    constexpr int DodgeKey = VK_SHIFT;
    constexpr float DodgeTime = 0.25f;
    constexpr float DodgeDistance = 180.0f;     // 처음 빠르고 끝에서 느려진다
    constexpr float DodgeCooldownTime = 0.4f;
    constexpr float PerfectDodgeWindow = 0.12f; // 시작 후 이 안에 공격이 닿으면 완벽 회피
    constexpr float DodgeGhostInterval = 0.04f; // 흰 잔상 간격
    constexpr int DodgeFrame = 0;               // 돌진 시트 1번 칸(웅크림)을 쓴다

    // 칼 베기 3연타: 시트 11칸을 세 타가 나눠 쓴다
    constexpr float AttackFrameTimes[11] = {
        0.04f, 0.06f, 0.06f, 0.08f,  // 1타 찌르기: 0~3
        0.05f, 0.06f, 0.08f,         // 2타 올려 베기: 4~6
        0.08f, 0.07f, 0.10f, 0.10f,  // 3타 내려 베기: 7~10 (10은 칼 넣기)
    };
    constexpr int AttackFirstFrame[3] = {0, 4, 7};
    constexpr int AttackActiveFrame[3] = {1, 5, 8};  // 이 칸이 되는 순간 칼 상자를 만든다
    constexpr int AttackLastFrame[3] = {3, 6, 10};
    constexpr int AttackHitCount = 3;
    // 칼 상자 (발 기준, 오른쪽을 볼 때). 베기 궤적 그림과 맞췄다. 3타는 몸을 감아 앞뒤를 다 벤다
    constexpr float AttackBoxFront[3] = {130.0f * S, 120.0f * S, 130.0f * S};
    constexpr float AttackBoxBack[3] = {10.0f * S, 20.0f * S, 130.0f * S};
    constexpr float AttackBoxHeight[3] = {120.0f * S, 200.0f * S, 110.0f * S};
    constexpr float AttackBoxBelow = 4.0f;  // 땅에 선 적의 발에 닿게 발보다 조금 아래까지
    constexpr float AttackStepSpeed = 300.0f;  // 베는 칸까지 앞으로 미끄러지는 속도
    // 방패에 막혔을 때 튕기는 속도·마찰. 밀리는 거리 ≈ 속도² / (2 × 마찰) ≈ 20px
    constexpr float BlockRecoilSpeed = 280.0f;
    constexpr float BlockRecoilFriction = 2000.0f;

    // 베기 궤적 (slash_vfx.png): 384칸 가로 4 × 세로 3. 줄 = 타, 칸 = 굵음 → 얇아짐 → 조각 → 꽃잎
    // 그림은 칸의 (192, 330)에 발이 있는 캐릭터 기준이다.
    constexpr float SlashCellSize = 384.0f;
    constexpr int SlashColumns = 4;
    constexpr int SlashRows = 3;
    constexpr float SlashFrameTimes[SlashColumns] = {0.03f, 0.05f, 0.05f, 0.06f};
    // 오른쪽을 볼 때 칸 왼쪽 위가 발에서 떨어진 거리
    constexpr float SlashOffsetX[SlashRows] = {-112.0f, -142.0f, -192.0f};
    constexpr float SlashOffsetY[SlashRows] = {-350.0f, -330.0f, -330.0f};
    // 칸에서 이 높이보다 위는 캐릭터 뒤, 아래는 앞에 그린다 (3타 링이 몸을 감아 보이게)
    constexpr float SlashSplitY[SlashRows] = {0.0f, 384.0f, 260.0f};
    constexpr float SlashScale[SlashRows] = {0.75f * S, 0.75f * S, 0.75f * S};

    // 발밑 먼지: 달리기 시트에서 발이 땅을 딛는 칸
    constexpr int RunStepFrameA = 0;
    constexpr int RunStepFrameB = 4;
    constexpr float RunDustBehind = 20.0f * S;  // 발보다 이만큼 뒤에서 피어난다
    constexpr float LandDustSpread = 12.0f * S; // 착지 먼지 두 개의 좌우 간격

    float Clamp(float value, float low, float high)
    {
        return std::max(low, std::min(value, high));
    }
}

bool Player::Initialize(ID3D11Device* device, Audio& newAudio)
{
    // 소리는 없어도 게임은 되므로 실패해도 넘어간다. (Load가 이유를 로그에 남긴다.)
    audio = &newAudio;
    throwSound = audio->Load(L"kunai_throw.wav");
    slashSounds[0] = audio->Load(L"slash_1.wav");
    slashSounds[1] = audio->Load(L"slash_2.wav");
    slashSounds[2] = audio->Load(L"slash_3.wav");
    footstepSounds[0] = audio->Load(L"footstep_1.wav");
    footstepSounds[1] = audio->Load(L"footstep_2.wav");
    footstepSounds[2] = audio->Load(L"footstep_3.wav");

    return LoadSprite(idleTexture, device, L"hero_idle.png") &&
           LoadSprite(runTexture, device, L"hero_run.png") &&
           LoadSprite(throwTexture, device, L"hero_throw.png") &&
           LoadSprite(airThrowTexture, device, L"hero_air_throw.png") &&
           LoadSprite(airSlashTexture, device, L"hero_air_slash.png") &&
           LoadSprite(blinkOutTexture, device, L"hero_blink_out.png") &&
           LoadSprite(blinkInTexture, device, L"hero_blink_in.png") &&
           LoadSprite(wallClingTexture, device, L"hero_wall_cling.png") &&
           LoadSprite(wallJumpTexture, device, L"hero_wall_jump.png") &&
           LoadSprite(dashTexture, device, L"hero_dash_slash.png") &&
           LoadSprite(jumpTexture, device, L"hero_jump.png") &&
           LoadSprite(doubleJumpTexture, device, L"hero_double_jump.png") &&
           LoadSprite(attackTexture, device, L"hero_attack.png") &&
            LoadSprite(specialTexture, device, L"hero_special.png") &&
           LoadSprite(slashTexture, device, L"slash_vfx.png") &&
           dashEffects.Initialize(device) &&
           dust.Initialize(device);
}

void Player::Update(const Input& input, float deltaTime, Kunai& kunai, StaminaBar& stamina)
{
    backTime = std::max(0.0f, backTime - deltaTime);
    quickDrawTime = std::max(0.0f, quickDrawTime - deltaTime);
    if (IsOnGround())
        airSlashUsed = false;
    if (backTime == 0.0f)
        backTarget = nullptr;
    // 숫자키로 쿠나이 종류를 고른다. 어떤 동작 중이든 바꿀 수 있다.
    if (input.WasPressed('1'))
    {
        selectedKunai = KunaiKind::Normal;
    }
    if (input.WasPressed('2'))
    {
        selectedKunai = KunaiKind::Explosive;
    }
    if (input.WasPressed('3'))
    {
        selectedKunai = KunaiKind::Piercing;
    }

    // 이펙트는 동작과 상관없이 계속 흐려지고 흩날린다.
    dashEffects.Update(deltaTime);
    dust.Update(deltaTime);
    if (slashActive)
    {
        slashTime += deltaTime;
        if (slashTime >= SlashFrameTimes[0] + SlashFrameTimes[1] + SlashFrameTimes[2] + SlashFrameTimes[3])
        {
            slashActive = false;
        }
    }
    if (dodgeCooldown > 0.0f)
    {
        dodgeCooldown -= deltaTime;
    }
    // 방패에 막혀 튕기는 중: 어떤 동작이든 뒤로 밀리고, 속도는 마찰로 점점 줄어든다.
    if (recoilSpeed != 0.0f)
    {
        MoveBy(recoilSpeed * deltaTime, 0.0f);
        const float slow = BlockRecoilFriction * deltaTime;
        recoilSpeed = recoilSpeed > 0.0f ? std::max(0.0f, recoilSpeed - slow) : std::min(0.0f, recoilSpeed + slow);
    }

    if (state == State::Dodge)
    {
        UpdateDodge(deltaTime);
        return;
    }

    // 회피는 던지기·베기 중에도 끊고 나갈 수 있다. 돌진 중에는 안 된다 (돌진이 이미 무적이다).
    if (state != State::Dash && TryStartDodge(input))
    {
        return;
    }

    // 던지는 중에도 조준 방향과 독립적으로 움직인다.
    if (state == State::Throw)
    {
        UpdateThrow(input, deltaTime, kunai);
        return;
    }

    // 도착 연출 중 누른 공격은 연출이 끝나는 순간 실행한다.
    if (state == State::Dash)
    {
        if (input.WasLeftClicked())
            BufferDashAttack();
        if (wallSide != 0.0f && input.WasPressed(JumpKey))
        {
            wallJumpQueued = true;
        }
        UpdateDash(deltaTime, kunai);
        if (dashArrived && input.WasRightClicked())
        {
            dashAttackQueued = false;
            StartThrow(input, stamina);
            return;
        }
        if (state != State::Dash && dashAttackQueued)
            StartAttackHit(input, 0);
        return;
    }

    // 베는 동안은 걷지 않고 베기만 진행한다.
    if (state == State::Attack)
    {
        UpdateAttack(input, deltaTime, kunai);
        return;
    }

    // 동시에 누르면 이전 쿠나이 대신 새 투척에 R을 예약한다.
    if (!input.WasRightClicked() && TryStartDash(input, kunai))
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

    if (state == State::WallCling)
    {
        if (!TouchingWall())
        {
            ChangeState(State::Air);
        }
        else if (input.WasPressed(JumpKey))
        {
            StartWallJump();
            return;
        }
        else if (input.WasRightClicked())
        {
            StartThrow(input, stamina);
            return;
        }
        else if (input.WasLeftClicked())
        {
            facingLeft = wallSide > 0.0f;
            StartAttackHit(input, 0);
            return;
        }
        else if (moveDirection == -wallSide)
        {
            ChangeState(State::Air);
        }
        else
        {
            const bool up = input.IsDown('W') || input.IsDown(VK_UP);
            const bool down = input.IsDown('S') || input.IsDown(VK_DOWN);
            if (up != down)
                ClimbWall(up ? -1.0f : 1.0f, deltaTime);
            return;
        }
    }
    if (state == State::WallJump)
    {
        moveDirection = -wallSide;
    }

    if (moveDirection < 0.0f)
    {
        facingLeft = true;
    }
    else if (moveDirection > 0.0f)
    {
        facingLeft = false;
    }

    // 벽이 있으면 그 앞에서 멈춘다.
    MoveBy(moveDirection * MoveSpeed * deltaTime, 0.0f);

    // 점프했거나 벽·천장 쿠나이로 돌진했다면 공중이므로 떨어진다.
    ApplyGravity(deltaTime);
    stateTime += deltaTime;

    // 땅에 닿으면 2단 점프를 다시 쓸 수 있다.
    if (IsOnGround())
    {
        canDoubleJump = true;
        canAirDodge = true;
    }

    if (input.WasRightClicked())
    {
        StartThrow(input, stamina);
        // 아래의 상태 전환이 방금 바꾼 Throw 상태를 덮어쓰지 않게 바로 끝낸다.
        return;
    }

    // 웅크림 중(막 뛰려는 순간)만 빼고 땅에서도 공중에서도 벨 수 있다.
    if (input.WasLeftClicked() && state != State::JumpSquat)
    {
        StartAttackHit(input, 0);
        return;
    }

    // 땅에 서 있을 때만 뛸 수 있다. 착지 칸 중에도 바로 다시 뛸 수 있다.
    const bool canJump = state == State::Idle || state == State::Run || state == State::Land;
    if (canJump && IsOnGround() && input.WasPressed(JumpKey))
    {
        ChangeState(State::JumpSquat);
        return;
    }
    // 공중에서 한 번 더 뛴다 (2단 점프). 앞으로 한 바퀴 돌면서 첫 점프보다 조금 낮게 오른다.
    if ((state == State::Air || state == State::WallJump) && canDoubleJump && input.WasPressed(JumpKey))
    {
        canDoubleJump = false;          // 이번 공중에서는 다 썼다
        velocityY = -DoubleJumpSpeed;   // 떨어지던 중이어도 위로 다시 튀어 오른다
        ChangeState(State::DoubleJump);
        dust.Spawn(feetX, feetY, facingLeft);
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
            // 박차고 오른 자리에 먼지. 바라보는 반대쪽(뒤)으로 흘러간다.
            dust.Spawn(feetX, feetY, facingLeft);
        }
        break;
    case State::Air:
    case State::WallJump:
        if (state == State::WallJump && stateTime >= WallJumpTime)
        {
            ChangeState(State::Air);
            stateTime = TakeoffShowTime;
        }
        if (IsOnGround())
        {
            ChangeState(State::Land);
            // 착지하면 먼지가 양옆으로 퍼진다. 그림은 왼쪽으로 흐르므로 오른쪽 것만 뒤집는다.
            dust.Spawn(feetX - LandDustSpread, feetY, false);
            dust.Spawn(feetX + LandDustSpread, feetY, true);
        }
        break;
    case State::DoubleJump:
        if (IsOnGround())
        {
            // 한 바퀴를 다 돌기 전에 낮은 발판에 닿을 수도 있다.
            ChangeState(State::Land);
            dust.Spawn(feetX - LandDustSpread, feetY, false);
            dust.Spawn(feetX + LandDustSpread, feetY, true);
        }
        else if (stateTime >= DoubleJumpTime)
        {
            ChangeState(State::Air);
            // ChangeState가 stateTime을 0으로 되돌리는데, 아직 위로 오르는 중이라
            // GetJumpFrame()이 "박차고 오름" 칸을 다시 고른다. 그 칸을 건너뛰게 시간을 넘겨 둔다.
            stateTime = TakeoffShowTime;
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
    else if (state == State::DoubleJump)
    {
        doubleJumpAnimation.Update(deltaTime);
    }
    else if (state == State::Run)
    {
        const int previousFrame = runAnimation.GetFrame();
        runAnimation.Update(deltaTime);
        // 발이 땅을 딛는 칸으로 막 넘어갔으면 발 뒤에 먼지를 하나 남긴다.
        const int frame = runAnimation.GetFrame();
        if (frame != previousFrame && (frame == RunStepFrameA || frame == RunStepFrameB))
        {
            const float facing = facingLeft ? -1.0f : 1.0f;
            dust.Spawn(feetX - facing * RunDustBehind, feetY, facingLeft);

            // 먼지와 같은 순간에 발소리.
            PlaySound(footstepSounds[nextFootstep]);
            nextFootstep = (nextFootstep + 1) % 3;
        }
    }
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
    // 빛줄기와 잔상은 캐릭터 뒤에 깔린다.
    dashEffects.DrawBehind(spriteRenderer, dashTexture);
    // 먼지는 발에 가려지도록 캐릭터 뒤에 깐다.
    dust.Draw(spriteRenderer);

    // 베기 궤적 중 캐릭터 뒤에 깔 부분 (2타 전부, 3타 링 윗부분).
    // 머리·몸에 겹치는 부분이 가려져서 칼이 몸 뒤에서 돌아 나오는 것처럼 보인다.
    DrawSlash(spriteRenderer, true);

    // 발 위치에 맞춰 그리는 건 CharacterBase::DrawFrame이 한다. 여기서는 그림과 칸만 고른다.
    switch (state)
    {
    case State::Idle:
        DrawFrame(spriteRenderer, idleTexture, idleAnimation.GetUvRect());
        break;
    case State::Run:
        DrawFrame(spriteRenderer, runTexture, runAnimation.GetUvRect());
        break;
    case State::Throw:
        if (airThrow && !IsOnGround())
        {
            constexpr int poses[] = {0, 1, 2, 2, 3, 3};
            DrawFrame(spriteRenderer, airThrowTexture, dashAnimation.GetUvRectOf(poses[throwAnimation.GetFrame()]));
        }
        else
        {
            constexpr int poses[] = {0, 1, 3, 3, 4, 5};
            DrawFrame(spriteRenderer, throwTexture, throwAnimation.GetUvRectOf(poses[throwAnimation.GetFrame()]));
        }
        break;
    case State::WallCling:
        DrawFrame(spriteRenderer, wallClingTexture, dashAnimation.GetUvRectOf(MotionFrame(stateTime, 1.0f)));
        break;
    case State::WallJump:
        // 원본은 오른쪽 벽에서 왼쪽으로 뛴다. 이동 방향과 반대로 뒤집는다.
        spriteRenderer.SetSmooth(true);
        spriteRenderer.Draw(wallJumpTexture, std::round(feetX - DrawPivotX), std::round(feetY - DrawPivotY),
                            DrawSize, DrawSize, !facingLeft, dashAnimation.GetUvRectOf(MotionFrame(stateTime, WallJumpTime)));
        spriteRenderer.SetSmooth(false);
        break;
    case State::Dash:
    {
        if (!dashArrived && dashTime < DashStartTime)
        {
            DrawFrame(spriteRenderer, blinkOutTexture, dashAnimation.GetUvRectOf(MotionFrame(dashTime, DashStartTime)));
            break;
        }
        if (dashArrived && !IsOnGround())
        {
            DrawFrame(spriteRenderer, blinkInTexture, dashAnimation.GetUvRectOf(MotionFrame(dashTime, DashArriveTime)));
            break;
        }
        const int frame = GetDashFrame();
        // 땅을 딛는 1·4번은 똑바로, 날아가는 2·3번만 돌진 방향으로 기울인다.
        const bool flying = (frame == 1 || frame == 2);
        DrawFrame(spriteRenderer, dashTexture, dashAnimation.GetUvRectOf(frame),
                  flying ? dashAngle : 0.0f);
        break;
    }
    case State::JumpSquat:
    case State::Air:
    case State::Land:
        DrawFrame(spriteRenderer, jumpTexture, jumpAnimation.GetUvRectOf(GetJumpFrame()));
        break;
    case State::DoubleJump:
        DrawFrame(spriteRenderer, doubleJumpTexture, doubleJumpAnimation.GetUvRect());
        break;
    case State::Attack:
        if (strike == Strike::Air)
        {
            const int pose = attackFrame < AttackActiveFrame[attackHit] ? 0 :
                             attackFrame == AttackActiveFrame[attackHit] ? 2 : 3;
            const bool windup = pose == 0 && attackFrameTime >= AttackFrameTimes[attackFrame] * 0.5f;
            DrawFrame(spriteRenderer, airSlashTexture, dashAnimation.GetUvRectOf(windup ? 1 : pose));
        }
        else if (strike == Strike::Combo && attackHit < 2)
            DrawFrame(spriteRenderer, attackTexture, attackAnimation.GetUvRectOf(attackFrame));
        else
            DrawSpecial(spriteRenderer);
        break;
    case State::Dodge:
        DrawFrame(spriteRenderer, dashTexture, dashAnimation.GetUvRectOf(DodgeFrame));
        break;
    }

    // 베기 궤적 중 캐릭터 앞에 그릴 부분 (1타 전부, 3타 링 아랫부분).
    DrawSlash(spriteRenderer, false);

    // 꽃잎은 캐릭터 앞에서 흩날린다.
    dashEffects.DrawFront(spriteRenderer);
}

void Player::DrawSpecial(SpriteRenderer& renderer) const
{
    // 362px 정사각형 4x3 시트. 자세마다 발 중심을 맞추고 좌우 반전에도 고정한다.
    constexpr float pivotX[] = {181,194,163,173, 190,192,188,174, 192,132,180,172};
    constexpr float pivotY[] = {295,290,290,290, 248,299,299,280, 275,273,274,274};
    constexpr float scale = 0.52f * S;
    constexpr float size = 362.0f * scale;
    const int row = strike == Strike::Plunge ? 1 : strike == Strike::QuickDraw ? 2 : 0;
    const int col = attackFrame - AttackFirstFrame[attackHit];
    const int index = row * 4 + col;
    const float left = facingLeft ? size - pivotX[index] * scale : pivotX[index] * scale;
    const UvRect uv{col / 4.0f, row / 3.0f, 0.25f, 1.0f / 3.0f};
    renderer.Draw(specialTexture, std::round(feetX - left), std::round(feetY - pivotY[index] * scale),
                  size, size, facingLeft, uv);
}

void Player::DrawSlash(SpriteRenderer& spriteRenderer, bool behind) const
{
    if (!slashActive)
    {
        return;
    }

    // 칸에서 이번에 그릴 세로 범위. 나누는 줄 위쪽은 캐릭터 뒤, 아래쪽은 앞에 그린다.
    const float split = SlashSplitY[slashRow];
    const float top = behind ? 0.0f : split;
    const float bottom = behind ? split : SlashCellSize;
    if (bottom <= top)
    {
        return;
    }

    // 지난 시간으로 칸(시작 → 가득 → 흩어짐 → 사라짐)을 고른다.
    int column = 0;
    float time = slashTime;
    while (column < SlashColumns - 1 && time >= SlashFrameTimes[column])
    {
        time -= SlashFrameTimes[column];
        ++column;
    }
    const float cellU = 1.0f / static_cast<float>(SlashColumns);
    const float cellV = 1.0f / static_cast<float>(SlashRows);
    // 칸 안의 세로 범위(top ~ bottom)만 잘라 온다.
    const float rowV = static_cast<float>(slashRow) * cellV;
    const UvRect uv{static_cast<float>(column) * cellU, rowV + cellV * (top / SlashCellSize),
                    cellU, cellV * ((bottom - top) / SlashCellSize)};

    // 발을 기준으로 줄여 그린다. 칸 안의 거리(오프셋, 나누는 높이)도 같은 비율로 줄인다.
    const float scale = SlashScale[slashRow];
    const float size = SlashCellSize * scale;
    // 왼쪽을 보면 발을 축으로 좌우를 뒤집는다: 칸의 왼쪽 끝이 발 반대편으로 간다.
    const float offsetX = SlashOffsetX[slashRow] * scale;
    const float x = slashFacingLeft ? slashFeetX - offsetX - size : slashFeetX + offsetX;
    // 발도술은 검 높이에 얇고 빠른 일섬을 남긴다.
    const float verticalScale = quickDrawSlash ? scale * 0.25f : scale;
    const float y = slashFeetY + (SlashOffsetY[slashRow] + top) * verticalScale
                    - (quickDrawSlash ? 31.0f : 0.0f);
    spriteRenderer.SetSmooth(true);  // 정수 배가 아닌 크기로 줄여 그리므로
    spriteRenderer.Draw(slashTexture, std::round(x), std::round(y), size, (bottom - top) * verticalScale,
                        slashFacingLeft, uv);
    spriteRenderer.SetSmooth(false);
}

void Player::BufferDashAttack()
{
    if (state == State::Dash && dashArrived && dashEnemySide != 0.0f)
        dashAttackQueued = true;
}

void Player::ForgetEnemy(const Enemy* enemy)
{
    if (backTarget == enemy)
        backTarget = nullptr;
    if (pendingAttackBox.backAttackTarget == enemy)
        pendingAttackBox.backAttackTarget = nullptr;
}

void Player::EnterRoom(float x, float y)
{
    backTarget = pendingAttackBox.backAttackTarget = nullptr;
    backTime = 0.0f;
    quickDrawTime = 0.0f;
    airSlashUsed = false;
    dashAttackQueued = false;
    SetFeetPosition(x, y);
    attackBoxPending = impactPending = slashActive = false;
    recoilSpeed = 0.0f;
    canDoubleJump = canAirDodge = true;
    velocityY = 0.0f;
    throwPending = false;  // 지난 방에서 놓은 쿠나이는 따라오지 않는다
    ChangeState(State::Idle);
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
    case State::WallCling:
    case State::WallJump:
    case State::Air:
    case State::Land:
        // 칸은 GetJumpFrame()이 stateTime과 속도로 고르므로 따로 되돌릴 것이 없다.
        break;
    case State::DoubleJump:
        // 두 번째 2단 점프부터도 한 바퀴를 처음 칸부터 보여 준다.
        doubleJumpAnimation.Reset();
        break;
    case State::Attack:
        // 몇 번째 타부터 시작할지는 StartAttackHit()가 정한다.
        break;
    case State::Dodge:
        // 방향과 출발점은 TryStartDodge()가 정한다.
        break;
    }
}

void Player::StartAttackHit(const Input& input, int hit)
{
    const bool plunge = !IsOnGround() && input.IsDown('S');
    const bool quickDraw = hit == 0 && quickDrawTime > 0.0f;
    if (!quickDraw && !plunge && !IsOnGround() && airSlashUsed)
        return;
    strike = quickDraw ? Strike::QuickDraw : plunge ? Strike::Plunge :
             IsOnGround() ? Strike::Combo : Strike::Air;
    if (strike == Strike::Air)
        airSlashUsed = true;
    if (strike == Strike::Plunge)
    {
        hit = 2;
        velocityY = 0.0f;
    }
    quickDrawTime = 0.0f;
    ChangeState(State::Attack);

    // 타마다 방향키를 보고 돌아설 수 있다. 그래야 연타 중에 뒤의 적도 벨 수 있다.
    if (input.IsDown(VK_LEFT) || input.IsDown('A'))
    {
        facingLeft = true;
    }
    else if (input.IsDown(VK_RIGHT) || input.IsDown('D'))
    {
        facingLeft = false;
    }

    pendingAttackBox.backAttackTarget = hit == 0 ? backTarget : nullptr;
    if (pendingAttackBox.backAttackTarget)
        facingLeft = backTarget->GetFeetX() < feetX;
    backTarget = nullptr;
    dashAttackQueued = false;
    attackHit = hit;
    attackFrame = AttackFirstFrame[hit];
    attackFrameTime = 0.0f;
    attackQueued = false;
    slashSpawned = false;

    // 휘두르는 소리는 타가 시작될 때 낸다. 칼이 맞는 칸이 0.04~0.08초 뒤라 소리가 살짝 먼저 들린다.
    if (strike != Strike::Plunge)
        PlaySound(slashSounds[hit]);
}

void Player::PlaySound(Audio::SoundId sound, float volume, float pitch)
{
    if (audio)
    {
        audio->Play(sound, volume, pitch);
    }
}

void Player::UpdateAttack(const Input& input, float deltaTime, Kunai& kunai)
{
    const bool plunge = strike == Strike::Plunge;
    if (plunge && !slashSpawned)
    {
        // 검을 든 뒤 하강 자세를 착지할 때까지 유지한다.
        if (attackFrame == AttackActiveFrame[attackHit])
        {
            MoveBy(0.0f, 1150.0f * deltaTime);
            if (IsOnGround())
            {
                ++attackFrame;
                attackFrameTime = 0.0f;
                PlaySound(slashSounds[attackHit]);
            }
        }
    }
    else
        ApplyGravity(deltaTime);

    // 베는 중에도 돌진으로 끊고 나갈 수 있다.
    if (TryStartDash(input, kunai))
    {
        return;
    }

    // 칼이 맞는 칸부터 누른 클릭은 기억해 뒀다가, 이번 타가 끝날 때 다음 타로 잇는다.
    // (너무 일찍 누른 클릭까지 받으면 연타를 막 눌러도 저절로 3타까지 가 버린다.)
    if (strike == Strike::Combo && input.WasLeftClicked() && attackFrame >= AttackActiveFrame[attackHit])
    {
        attackQueued = true;
    }

    // 칼이 맞는 칸까지는 앞으로 조금 미끄러진다.
    if (!plunge && attackFrame <= AttackActiveFrame[attackHit])
    {
        const float facing = facingLeft ? -1.0f : 1.0f;
        MoveBy(facing * AttackStepSpeed * deltaTime, 0.0f);
    }

    // 프레임이 느리면 한 번에 여러 칸을 넘길 수 있으므로 while로 넘긴다.
    attackFrameTime += deltaTime;
    while (attackFrameTime >= AttackFrameTimes[attackFrame])
    {
        if (plunge && attackFrame == AttackActiveFrame[attackHit])
        {
            attackFrameTime = 0.0f;
            break;
        }
        attackFrameTime -= AttackFrameTimes[attackFrame];

        if (attackFrame < AttackLastFrame[attackHit])
        {
            ++attackFrame;
            continue;
        }

        // 이번 타의 마지막 칸까지 보여 줬다. 눌러 둔 클릭이 있으면 다음 타, 없으면 대기로.
        if (attackQueued && IsOnGround() && attackHit + 1 < AttackHitCount)
        {
            StartAttackHit(input, attackHit + 1);
        }
        else
        {
            // 이동 키를 누르고 있으면 다음 프레임의 Update가 바로 달리기로 바꾼다.
            ChangeState(IsOnGround() ? State::Idle : State::Air);
        }
        return;
    }

    // 칼이 맞는 칸이 되면 이번 타의 궤적을 한 번 띄운다.
    // 프레임이 느려 그 칸을 건너뛰어도 띄우도록 ==가 아니라 >=로 본다.
    if (!slashSpawned && attackFrame >= AttackActiveFrame[attackHit] + (plunge ? 1 : 0))
    {
        slashSpawned = true;
        slashActive = strike != Strike::Air; // 공중 시트에는 검기가 그려져 있다.
        quickDrawSlash = strike == Strike::QuickDraw;
        slashRow = attackHit;
        slashTime = 0.0f;
        slashFeetX = feetX;
        slashFeetY = feetY + (plunge ? 10.0f : 0.0f);
        slashFacingLeft = facingLeft;

        // 같은 순간에 칼 상자를 만든다.
        const float front = AttackBoxFront[attackHit];
        const float back = AttackBoxBack[attackHit];
        pendingAttackBox.left = facingLeft ? feetX - front : feetX - back;
        pendingAttackBox.right = facingLeft ? feetX + back : feetX + front;
        pendingAttackBox.top = feetY - AttackBoxHeight[attackHit];
        pendingAttackBox.bottom = feetY + AttackBoxBelow;
        pendingAttackBox.hit = attackHit;
        attackBoxPending = true;
    }
}

void Player::StartThrow(const Input& input, StaminaBar& stamina)
{
    // 고른 쿠나이의 스태미나가 있으면 그걸, 모자라면 기본 쿠나이가 나간다 (던지기 → 돌진 흐름을 끊지 않는다).
    // 비용은 종류마다 GetKunaiInfo 표에서 읽으므로 종류가 늘어도 이 코드는 그대로다.
    const float cost = GetKunaiInfo(selectedKunai).cost;
    throwKind = KunaiKind::Normal;
    if (cost <= 0.0f || stamina.TrySpend(cost))
    {
        throwKind = selectedKunai;
    }

    // 마우스는 화면 좌표라, 카메라 위치를 더해 세계 좌표로 바꾼다.
    const float mouseWorldX = input.GetMouseX() + cameraX;
    const float mouseWorldY = input.GetMouseY() + cameraY;

    // 마우스 쪽으로 돌아선다.
    facingLeft = mouseWorldX < feetX;

    // 준비 동작 중에도 클릭한 지점을 유지한다.
    throwTargetX = mouseWorldX;
    throwTargetY = mouseWorldY;
    kunaiReleased = false;
    dashDuringWindup = input.WasPressed(DashKey);

    airThrow = !IsOnGround();
    ChangeState(State::Throw);
}

void Player::UpdateThrow(const Input& input, float deltaTime, Kunai& kunai)
{
    const int right = input.IsDown(VK_RIGHT) || input.IsDown('D');
    const int left = input.IsDown(VK_LEFT) || input.IsDown('A');
    MoveBy((right - left) * MoveSpeed * deltaTime, 0.0f);
    if (!kunaiReleased && input.WasPressed(DashKey))
        dashDuringWindup = true;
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
        ReleaseKunai();
        kunaiReleased = true;
    }

    // 마지막 칸까지 다 보여 줬으면 대기로 돌아간다.
    // 이동 키를 누르고 있으면 다음 프레임의 Update가 바로 달리기로 바꾼다.
    if (throwAnimation.IsFinished())
    {
        ChangeState(IsOnGround() ? State::Idle : State::Air);
    }
}

void Player::ReleaseKunai()
{
    PlaySound(throwSound, 0.9f);
    // 바라보는 쪽: 오른쪽이면 +1, 왼쪽이면 -1
    const float facing = facingLeft ? -1.0f : 1.0f;

    const bool airborne = airThrow && !IsOnGround();
    const float handX = feetX + (airborne ? 55.0f * S : HandOffsetX) * facing;
    const float handY = feetY + (airborne ? -76.0f * S : HandOffsetY);

    // 방향 = 목표 - 출발. 길이는 Kunai::Throw가 1로 맞춘다.
    const float aimX = throwTargetX - handX;
    const float aimY = throwTargetY - handY;

    // 직접 던지지 않고 요청만 남긴다. Game이 이 종류의 쿠나이를 새로 만들어 던진다.
    pendingThrow = ThrowRequest{handX, handY, aimX, aimY, throwKind, dashDuringWindup};
    throwPending = true;
}

bool Player::TryStartDash(const Input& input, Kunai& kunai)
{
    if (input.WasPressed(DashKey))
        kunai.RequestDash();
    return kunai.ConsumeDashRequest() && StartDash(kunai);
}

bool Player::StartDash(const Kunai& kunai)
{
    backTarget = nullptr;
    dashAttackQueued = false;
    // 쿠나이가 박힌 면에 따라 설 자리를 정한다.
    const float normalX = kunai.GetSurfaceNormalX();
    const float normalY = kunai.GetSurfaceNormalY();
    wallSide = -normalX;
    wallJumpQueued = false;
    dashEnemySide = 0.0f;
    if (kunai.IsStuckInEnemy())
    {
        const Enemy& enemy = *kunai.GetStuckEnemy();
        if (!AimDashAtEnemy(enemy))
            return false;
    }
    else if (normalY < 0.0f)
    {
        // 바닥·발판 윗면: 그 위에 선다.
        dashTargetX = kunai.GetSurfaceX();
        dashTargetY = kunai.GetSurfaceY();
    }
    else if (normalY > 0.0f)
    {
        // 천장 아랫면: 머리가 천장에 닿게 매달리듯 도착한다.
        dashTargetX = kunai.GetSurfaceX();
        dashTargetY = kunai.GetSurfaceY() + bodyHeight;
    }
    else if (normalX != 0.0f)
    {
        // 벽면: 몸통이 벽에 붙고, 쿠나이가 몸 가운데 높이에 오게 한다.
        dashTargetX = kunai.GetSurfaceX() + normalX * bodyHalfWidth;
        dashTargetY = kunai.GetSurfaceY() + KunaiToFeetY;
    }
    else
    {
        return false;
    }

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
    // 적에게 가면 도착해서 적을 보고 있어야 한다. 이미 적 앞에 붙어 있어 거의 안 움직이는 경우도 적 쪽을 본다.
    if (dashEnemySide != 0.0f)
    {
        facingLeft = dashEnemySide > 0.0f;  // 적의 오른쪽에 서면 왼쪽(적)을 본다
    }

    // 그림은 오른쪽을 보는 수평 자세다. 왼쪽이면 좌우를 뒤집어 그리므로
    // 기울기도 뒤집힌 그림 기준으로 구한다. 화면 y가 아래로 커서 +가 시계 방향이다.
    const float angle = facingLeft ? std::atan2(-toY, -toX) : std::atan2(toY, toX);
    dashAngle = (toX == 0.0f && toY == 0.0f) ? 0.0f : Clamp(angle, -MaxDashTilt, MaxDashTilt);

    // 땅에서 출발하면 발밑에 먼지. (속도를 0으로 바꾸기 전에 봐야 정확하다.)
    if (IsOnGround())
    {
        dust.Spawn(feetX, feetY, facingLeft);
    }

    // 돌진하는 동안은 떨어지지 않으므로, 낙하 속도는 버린다.
    velocityY = 0.0f;

    // 거리와 상관없이 같은 시간에 도착한다 (DashMoveTime이 0이면 바로).
    dashStartX = feetX;
    dashStartY = feetY;
    dashDuration = DashMoveTime;

    // dashTime, dashArrived 초기화는 ChangeState가 한다.
    ChangeState(State::Dash);
    dashEffects.OnDashStart(feetX, feetY);
    return true;
}

bool Player::AimDashAtEnemy(const Enemy& enemy)
{
    if (enemy.IsDead())
        return false;
    const float rear = enemy.IsFacingLeft() ? 1.0f : -1.0f;
    const float y = enemy.GetFeetY();
    // 지상 적은 절벽이나 함정 위에 나타나지 않는다. 좁은 곳은 간격부터 줄인다.
    for (float side : {rear, -rear})
    {
        for (float gap : {BehindGap, 1.0f})
        {
            const float x = enemy.GetFeetX() + side * (enemy.GetBodyHalfWidth() + bodyHalfWidth + gap);
            if (level && (level->OverlapsSolid(x - bodyHalfWidth, y - bodyHeight, x + bodyHalfWidth, y) ||
                          (enemy.NeedsFooting() && !level->IsSolidAt(x, y + 1)) ||
                          level->FindHazardAt(x, y) || level->HitPendulum(x, y, bodyHalfWidth, bodyHeight)))
                continue;
            dashEnemySide = side;
            dashTargetX = x;
            dashTargetY = y;
            facingLeft = side > 0;
            return true;
        }
    }
    return false;
}

bool Player::TouchingWall() const
{
    const float x = feetX + wallSide * (bodyHalfWidth + 1.0f);
    return level && wallSide != 0.0f && x >= 0.0f && x < level->GetWidth() &&
           !IsOnGround() && level->IsSolidAt(x, feetY - bodyHeight * 0.5f);
}

void Player::ClimbWall(float direction, float deltaTime)
{
    const float oldY = feetY;
    MoveBy(0.0f, direction * WallClimbSpeed * deltaTime);
    // 이동한 거리만큼 매달리기 시트를 앞뒤로 재생한다.
    stateTime = std::fmod(stateTime + 1.0f + (oldY - feetY) / 72.0f, 1.0f);
    if (IsOnGround())
    {
        ChangeState(State::Land);
        return;
    }
    if (TouchingWall())
        return;

    // 몸 중심이 벽 윗면을 넘으면, 머리 위와 발을 디딜 자리가 모두 빌 때만 올라선다.
    if (direction < 0.0f)
    {
        Level::SolidRect wall;
        const float edge = feetX + wallSide * (bodyHalfWidth + 1.0f);
        const float x = feetX + wallSide * (2.0f * bodyHalfWidth + 2.0f);
        if (level->FindSolidAt(edge, oldY - bodyHeight * 0.5f, wall) &&
            !level->OverlapsSolid(feetX - bodyHalfWidth, wall.top - bodyHeight, feetX + bodyHalfWidth, feetY) &&
            !level->OverlapsSolid(x - bodyHalfWidth, wall.top - bodyHeight, x + bodyHalfWidth, wall.top) &&
            level->IsSolidAt(x, wall.top + 1.0f))
        {
            SetFeetPosition(x, wall.top);
            ChangeState(State::Land);
        }
        else
        {
            feetY = oldY;
        }
        return;
    }
    ChangeState(State::Air);
}

void Player::StartWallJump()
{
    facingLeft = wallSide > 0.0f;
    velocityY = -JumpSpeed;
    ChangeState(State::WallJump);
}

void Player::UpdateDash(float deltaTime, Kunai& kunai)
{
    dashTime += deltaTime;

    if (dashArrived)
    {
        if (!TouchingWall())
        {
            ApplyGravity(deltaTime);
        }
        if (dashTime >= DashArriveTime)
        {
            if (TouchingWall())
            {
                facingLeft = wallSide < 0.0f;
                if (wallJumpQueued)
                {
                    StartWallJump();
                }
                else
                {
                    ChangeState(State::WallCling);
                }
            }
            else
            {
                ChangeState(IsOnGround() ? State::Idle : State::Air);
            }
        }
        return;
    }

    // 출발 위치에서 소멸한 다음 목표 지점으로 이동한다.
    if (dashTime < DashStartTime)
    {
        return;
    }

    // 날아간 시간의 비율 (0 → 1)
    const float moveTime = dashTime - DashStartTime;
    const float progress = dashDuration > 0.0f ? std::min(moveTime / dashDuration, 1.0f) : 1.0f;
    // 처음에 확 튀어 나가고 끝에서만 살짝 느려지게 한다 (ease-out).
    // 1 - (1 - p)^3 은 p=0일 때 기울기가 3이라 출발이 아주 빠르고, p=1에서 기울기가 0이다.
    const float remain = 1.0f - progress;
    const float eased = 1.0f - remain * remain * remain;

    // 적이 걸어 다니므로, 적에게 가는 돌진은 매 프레임 목표를 적의 지금 위치로 다시 잡는다.
    if (dashEnemySide != 0.0f && (!kunai.IsStuckInEnemy() || !AimDashAtEnemy(*kunai.GetStuckEnemy())))
    {
        dashEffects.OnDashArrive(feetX, feetY);
        ChangeState(IsOnGround() ? State::Idle : State::Air);
        return;
    }

    // 이번 프레임에 있어야 할 곳. 출발점과 목표 사이를 비율로 정하므로 목표를 지나칠 수 없다.
    const float wantX = dashStartX + (dashTargetX - dashStartX) * eased;
    const float wantY = dashStartY + (dashTargetY - dashStartY) * eased;

    const float previousX = feetX;
    const float previousY = feetY;
    const bool targetIsFree = level &&
        !level->OverlapsSolid(wantX - bodyHalfWidth, wantY - bodyHeight, wantX + bodyHalfWidth, wantY);
    if (dashDuration <= 0.0f && targetIsFree)
    {
        // 순간이동: 도착 자리가 비어 있으면 사이에 계단·벽이 있어도 바로 거기에 나타난다.
        // (길을 따라 움직이면 첫 벽에 걸려 멈춘다. 쿠나이는 날아서 거기까지 갔으니 가는 게 맞다)
        feetX = wantX;
        feetY = wantY;
    }
    else
    {
        // 날아가는 돌진, 또는 도착 자리가 벽에 걸릴 때: 길을 따라 움직인다.
        // 벽이나 모서리에 걸리면 막힌 축만 멈추고 다른 축으로는 미끄러지듯 계속 간다.
        MoveBy(wantX - feetX, wantY - feetY);
    }

    const int frame = GetDashFrame();
    const bool flying = (frame == 1 || frame == 2);
    const bool trailLeft = dashEnemySide != 0 ? feetX < previousX : facingLeft;
    dashEffects.OnDashMove(previousX, previousY, feetX, feetY, trailLeft,
                           dashAnimation.GetUvRectOf(frame), flying ? dashAngle : 0.0f);

    // 목표에 닿았거나, 시간이 다 됐는데 벽에 걸려 더 못 가면 도착으로 친다.
    const float leftX = dashTargetX - feetX;
    const float leftY = dashTargetY - feetY;
    const bool reached = leftX * leftX + leftY * leftY < 1.0f;
    const float movedX = feetX - previousX;
    const float movedY = feetY - previousY;
    const bool stuck = progress >= 1.0f && movedX * movedX + movedY * movedY < 0.25f;
    const bool timedOut = moveTime >= dashDuration + DashFinishTimeout;
    if (reached || stuck || timedOut)
    {
        Enemy* target = kunai.GetStuckEnemy();
        if (reached && target && target->IsFacingLeft() == (dashEnemySide > 0))
        {
            backTarget = target;
            backTime = BackAttackWindow;
            target->DelayTurn(BackAttackWindow + 0.1f);
        }
        kunai.Remove();  // 도착하면 쿠나이 회수
        quickDrawTime = reached ? BackAttackWindow : 0.0f;
        airSlashUsed = false;
        dashArrived = true;
        canDoubleJump = true;  // 공중에서 도착해도 2단 점프로 이어 갈 수 있다
        canAirDodge = true;    // 공중 회피도 다시 생긴다
        dashTime = 0.0f;
        impactPending = true;
        dashEffects.OnDashArrive(feetX, feetY, backTarget != nullptr);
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

bool Player::TryStartDodge(const Input& input)
{
    if (!input.WasPressed(DodgeKey) || dodgeCooldown > 0.0f)
    {
        return false;
    }
    // 공중에서는 한 번만 쓸 수 있다. 땅에 닿으면 다시 생긴다.
    const bool onGround = IsOnGround();
    if (!onGround && !canAirDodge)
    {
        return false;
    }
    if (!onGround)
    {
        canAirDodge = false;
    }

    // 방향키를 누르고 있으면 그쪽으로, 안 누르면 바라보는 반대쪽(뒤)으로 빠진다.
    // 뒤로 빠질 때는 적을 계속 보고 있도록 바라보는 방향을 바꾸지 않는다.
    const bool left = input.IsDown(VK_LEFT) || input.IsDown('A');
    const bool right = input.IsDown(VK_RIGHT) || input.IsDown('D');
    if (left != right)
    {
        dodgeDirection = left ? -1.0f : 1.0f;
        facingLeft = left;
    }
    else
    {
        dodgeDirection = facingLeft ? 1.0f : -1.0f;
    }

    if (onGround)
    {
        dust.Spawn(feetX, feetY, dodgeDirection < 0.0f);
    }
    velocityY = 0.0f;  // 회피하는 동안은 떨어지지 않는다 (공중 회피도 수평으로 쭉 빠진다)
    dodgeStartX = feetX;
    dodgeGhostTimer = 0.0f;  // 출발 자리에 바로 하나 찍는다
    perfectDodgeUsed = false;
    ChangeState(State::Dodge);
    return true;
}

void Player::UpdateDodge(float deltaTime)
{
    stateTime += deltaTime;
    const float progress = std::min(stateTime / DodgeTime, 1.0f);
    // 처음 확 빠지고 끝에서 멈추듯 느려진다 (ease-out). 돌진과 같은 식이다.
    const float remain = 1.0f - progress;
    const float eased = 1.0f - remain * remain * remain;
    const float wantX = dodgeStartX + dodgeDirection * DodgeDistance * eased;

    // 지나간 자리에 일정 간격으로 흰 잔상을 찍는다 (움직이기 전 자리).
    dodgeGhostTimer -= deltaTime;
    if (dodgeGhostTimer <= 0.0f)
    {
        dodgeGhostTimer += DodgeGhostInterval;
        dashEffects.SpawnDodgeGhost(feetX, feetY, facingLeft, dashAnimation.GetUvRectOf(DodgeFrame));
    }

    // 벽에 막히면 그 앞에서 멈춘다.
    MoveBy(wantX - feetX, 0.0f);

    if (progress >= 1.0f)
    {
        // 완벽 회피를 했으면 쿨타임 없이 바로 다시 쓸 수 있다.
        dodgeCooldown = perfectDodgeUsed ? 0.0f : DodgeCooldownTime;
        ChangeState(IsOnGround() ? State::Idle : State::Air);
    }
}

bool Player::IsInPerfectDodgeWindow() const
{
    return state == State::Dodge && !perfectDodgeUsed && stateTime < PerfectDodgeWindow;
}

void Player::OnAttackBlocked(float fromX)
{
    recoilSpeed = feetX < fromX ? -BlockRecoilSpeed : BlockRecoilSpeed;
}

void Player::StepOutOf(float left, float right)
{
    const float centerX = (left + right) * 0.5f;
    const float targetX = feetX >= centerX ? right + bodyHalfWidth : left - bodyHalfWidth;
    MoveBy(targetX - feetX, 0.0f);
}

void Player::OnPerfectDodge()
{
    perfectDodgeUsed = true;
    dashEffects.OnPerfectDodge(feetX, feetY, facingLeft, dashAnimation.GetUvRectOf(DodgeFrame));
}
