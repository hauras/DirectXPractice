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

#include "Game/Characters/PlayerTuning.h"

using namespace PlayerTuning;

void Player::UpdateMovement(const Input& input, float deltaTime, StaminaBar& stamina)
{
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
    MoveBy(moveDirection * MoveSpeed * (awakened ? 1.25f : 1.f) * deltaTime, 0.0f);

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

void Player::StepOutOf(float left, float right)
{
    const float centerX = (left + right) * 0.5f;
    const float targetX = feetX >= centerX ? right + bodyHalfWidth : left - bodyHalfWidth;
    MoveBy(targetX - feetX, 0.0f);
}
