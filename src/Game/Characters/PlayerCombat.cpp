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
    foxAttack = awakened;
    attackHit = hit;
    attackFrame = AttackFirstFrame[hit];
    attackFrameTime = 0.0f;
    attackQueued = false;
    slashSpawned = false;

    // 휘두르는 소리는 타가 시작될 때 낸다. 칼이 맞는 칸이 0.04~0.08초 뒤라 소리가 살짝 먼저 들린다.
    if (strike != Strike::Plunge)
        PlaySound(slashSounds[hit]);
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
    attackFrameTime += deltaTime * (foxAttack ? 1.3f : 1.f);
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
        foxSlash = !foxAttack ? -1 : strike == Strike::Combo ? attackHit :
                   strike == Strike::Air ? 3 : strike == Strike::QuickDraw ? 4 : 5;
        slashActive = foxAttack || strike != Strike::Air; // 공중 시트에는 검기가 그려져 있다.
        quickDrawSlash = strike == Strike::QuickDraw;
        slashRow = attackHit;
        slashTime = 0.0f;
        slashFeetX = feetX;
        slashFeetY = feetY + (plunge ? 10.0f : 0.0f);
        slashFacingLeft = facingLeft;

        // 같은 순간에 칼 상자를 만든다.
        const float range = foxAttack ? 1.3f : 1.f;
        const float front = AttackBoxFront[attackHit] * range;
        const float back = AttackBoxBack[attackHit] * range;
        pendingAttackBox.left = facingLeft ? feetX - front : feetX - back;
        pendingAttackBox.right = facingLeft ? feetX + back : feetX + front;
        pendingAttackBox.top = feetY - AttackBoxHeight[attackHit] * range;
        pendingAttackBox.bottom = feetY + AttackBoxBelow;
        pendingAttackBox.hit = attackHit;
        attackBoxPending = true;
        if (foxAttack && quickDrawSlash)
        {
            echoBox = pendingAttackBox;
            echoBox.backAttackTarget = nullptr;
            echoLeft = facingLeft;
            echoX = feetX;
            echoY = feetY;
            echoTime = 0;
        }
    }
}

void Player::StartThrow(const Input& input, StaminaBar& stamina)
{
    // 고른 쿠나이의 스태미나가 있으면 그걸, 모자라면 기본 쿠나이가 나간다 (던지기 → 돌진 흐름을 끊지 않는다).
    // 비용은 종류마다 GetKunaiInfo 표에서 읽으므로 종류가 늘어도 이 코드는 그대로다.
    throwAwakened = awakened;
    const float cost = GetKunaiInfo(selectedKunai).Cost(throwAwakened);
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
    MoveBy((right - left) * MoveSpeed * (awakened ? 1.25f : 1.f) * deltaTime, 0.0f);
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
    pendingThrow = ThrowRequest{handX, handY, aimX, aimY, throwKind, dashDuringWindup, throwAwakened};
    throwPending = true;
}

void Player::OnAttackBlocked(float fromX)
{
    recoilSpeed = feetX < fromX ? -BlockRecoilSpeed : BlockRecoilSpeed;
}

void Player::OnPerfectDodge()
{
    perfectDodgeUsed = true;
    dashEffects.OnPerfectDodge(feetX, feetY, facingLeft, dashAnimation.GetUvRectOf(DodgeFrame));
}
