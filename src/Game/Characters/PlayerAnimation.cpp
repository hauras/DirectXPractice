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

float Player::FoxTailOpacity() const
{
    if (state == State::Dash)
    {
        constexpr float vanish[] = {1.f, .45f, 0.f, 0.f};
        constexpr float emerge[] = {0.f, 0.f, .7f, 1.f};
        if (!dashArrived && dashTime < DashStartTime)
            return vanish[MotionFrame(dashTime, DashStartTime)];
        if (dashArrived && !IsOnGround())
            return emerge[MotionFrame(dashTime, DashArriveTime)];
    }
    return state != State::Hurt && int(invincibleTimer * 16.f) % 2 != 0 ? .4f : 1.f;
}

void Player::DrawRecoil(SpriteRenderer& r, float flight, float landing, float rise, float breath, float bow) const
{
    if (flight < 1.f)
    {
        const int frame = std::min(3,int(flight*4));
        const float tilt = .42f*std::sin(flight*3.14159f)*(facingLeft ? 1.f : -1.f);
        DrawFrame(r,{},hurtAirTexture,{frame*.25f,0,.25f,1},tilt);
        return;
    }
    // 같은 발 기준으로 착지 → 한쪽 무릎 → 발을 디디고 일어서기.
    const float glow = std::max(0.f,1.f-std::abs(rise-.46f)*4.f);
    const SpriteTint light{1,.84f,1,.35f*glow,1};
    if (landing<.12f)
        DrawFrame(r,{},hurtGroundTexture,{.5f,0,.25f,1});
    else if (landing<.32f || (rise>=.34f && rise<.48f))
        DrawPose(r,light,jumpTexture,jumpAnimation.GetUvRectOf(5));
    else if (rise<.34f)
        DrawPose(r,light,deathTexture,{.25f,0,.25f,1},0,0,0,breath,bow);
    else if (rise<.66f)
        DrawPose(r,light,deathTexture,{0,0,.25f,1});
    else
        DrawPose(r,light,idleTexture,idleAnimation.GetUvRectOf(int((rise-.66f)*10)));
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

    DrawEcho(spriteRenderer);
    DrawBody(spriteRenderer);
    DrawSlash(spriteRenderer, false);
    dashEffects.DrawFront(spriteRenderer);
}

void Player::DrawBody(SpriteRenderer& spriteRenderer) const
{
    SpriteTint tint;
    if (awakened) tint = {1,.64f,.91f,.18f,1};
    if (state != State::Hurt && state != State::Death && static_cast<int>(invincibleTimer * 16.0f) % 2 != 0)
        tint.opacity = 0.4f;

    switch (state)
    {
    case State::Death:
    {
        if (!IsOnGround() && deathFallTime < DeathFallLimit)
        {
            const int frame = MotionFrame(deathFallTime, HurtDuration);
            DrawPose(spriteRenderer, tint, hurtAirTexture, UvRect{frame * 0.25f, 0, 0.25f, 1});
            break;
        }
        const int frame = stateTime < 0.16f ? 0 : stateTime < 0.40f ? 1 : stateTime < 0.60f ? 2 : 3;
        tint.fill = std::max(0.0f, 1.0f - stateTime / HurtFlashTime);
        tint.opacity = std::min(1.0f, std::max(0.0f, (DeathDuration - stateTime) / 0.4f));
        DrawPose(spriteRenderer, tint, deathTexture, UvRect{frame * 0.25f, 0, 0.25f, 1});
        break;
    }
    case State::Hurt:
    {
        tint.fill = std::max(0.0f, 1.0f - stateTime / HurtFlashTime);
        const int frame = MotionFrame(stateTime, HurtDuration);
        const bool airborne = hurtInAir && !IsOnGround();
        DrawPose(spriteRenderer, tint, airborne ? hurtAirTexture : hurtGroundTexture,
                  UvRect{frame * 0.25f, 0.0f, 0.25f, 1.0f});
        break;
    }
    case State::Idle:
        DrawPose(spriteRenderer, tint, idleTexture, idleAnimation.GetUvRect());
        break;
    case State::Run:
        DrawPose(spriteRenderer, tint, runTexture, runAnimation.GetUvRect());
        break;
    case State::Throw:
        if (airThrow && !IsOnGround())
        {
            constexpr int poses[] = {0, 1, 2, 2, 3, 3};
            DrawPose(spriteRenderer, tint, airThrowTexture, dashAnimation.GetUvRectOf(poses[throwAnimation.GetFrame()]));
        }
        else
        {
            constexpr int poses[] = {0, 1, 3, 3, 4, 5};
            DrawPose(spriteRenderer, tint, throwTexture, throwAnimation.GetUvRectOf(poses[throwAnimation.GetFrame()]));
        }
        break;
    case State::WallCling:
        DrawPose(spriteRenderer, tint, wallClingTexture, dashAnimation.GetUvRectOf(MotionFrame(stateTime, 1.0f)));
        break;
    case State::WallJump:
        // 원본은 오른쪽 벽에서 왼쪽으로 뛴다. 이동 방향과 반대로 뒤집는다.
        DrawPose(spriteRenderer, tint, wallJumpTexture, dashAnimation.GetUvRectOf(MotionFrame(stateTime, WallJumpTime)));
        break;
    case State::Dash:
    {
        if (!dashArrived && dashTime < DashStartTime)
        {
            DrawPose(spriteRenderer, tint, blinkOutTexture, dashAnimation.GetUvRectOf(MotionFrame(dashTime, DashStartTime)));
            break;
        }
        if (dashArrived && executing)
        {
            const int frame = dashTime < .035f ? 8 : dashTime < .075f ? 9 : 10;
            DrawPose(spriteRenderer,tint,attackTexture,attackAnimation.GetUvRectOf(frame));
            break;
        }
        if (dashArrived && !IsOnGround())
        {
            DrawPose(spriteRenderer, tint, blinkInTexture, dashAnimation.GetUvRectOf(MotionFrame(dashTime, DashArriveTime)));
            break;
        }
        const int frame = GetDashFrame();
        // 땅을 딛는 1·4번은 똑바로, 날아가는 2·3번만 돌진 방향으로 기울인다.
        const bool flying = (frame == 1 || frame == 2);
        DrawPose(spriteRenderer, tint, dashTexture, dashAnimation.GetUvRectOf(frame),
                  flying ? dashAngle : 0.0f);
        break;
    }
    case State::JumpSquat:
    case State::Air:
    case State::Land:
        DrawPose(spriteRenderer, tint, jumpTexture, jumpAnimation.GetUvRectOf(GetJumpFrame()));
        break;
    case State::DoubleJump:
        DrawPose(spriteRenderer, tint, doubleJumpTexture, doubleJumpAnimation.GetUvRect());
        break;
    case State::Attack:
        if (foxAttack)
            DrawFoxAttack(spriteRenderer, tint);
        else if (strike == Strike::Air)
        {
            const int pose = attackFrame < AttackActiveFrame[attackHit] ? 0 :
                             attackFrame == AttackActiveFrame[attackHit] ? 2 : 3;
            const bool windup = pose == 0 && attackFrameTime >= AttackFrameTimes[attackFrame] * 0.5f;
            DrawPose(spriteRenderer, tint, airSlashTexture, dashAnimation.GetUvRectOf(windup ? 1 : pose));
        }
        else if (strike == Strike::Combo && attackHit < 2)
            DrawPose(spriteRenderer, tint, attackTexture, attackAnimation.GetUvRectOf(attackFrame));
        else
            DrawSpecial(spriteRenderer, tint);
        break;
    case State::Dodge:
        DrawPose(spriteRenderer, tint, dashTexture, dashAnimation.GetUvRectOf(DodgeFrame));
        break;
    }

}

void Player::DrawSpecial(SpriteRenderer& renderer, const SpriteTint& tint) const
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
    DrawPose(renderer, tint, specialTexture, uv, 0, left, pivotY[index] * scale);
}

void Player::DrawSlash(SpriteRenderer& spriteRenderer, bool behind) const
{
    if (!slashActive)
    {
        return;
    }

    // 칸에서 이번에 그릴 세로 범위. 나누는 줄 위쪽은 캐릭터 뒤, 아래쪽은 앞에 그린다.
    if (foxSlash >= 0)
    {
        DrawFoxSlash(spriteRenderer, behind);
        return;
    }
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
                        slashFacingLeft, uv, 0, awakened ? SpriteTint{1,.36f,.77f,.55f,1} : SpriteTint{});
    spriteRenderer.SetSmooth(false);
}
