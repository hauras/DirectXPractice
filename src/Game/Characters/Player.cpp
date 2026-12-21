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

bool Player::Initialize(ID3D11Device* device, Audio& newAudio)
{
    // 소리는 없어도 게임은 되므로 실패해도 넘어간다. (Load가 이유를 로그에 남긴다.)
    audio = &newAudio;
    throwSound = audio->Load(L"kunai_throw.wav");
    hurtSound = audio->Load(L"player_hurt.wav");
    deathSound = audio->Load(L"player_fall.wav");
    slashSounds[0] = audio->Load(L"slash_1.wav");
    slashSounds[1] = audio->Load(L"slash_2.wav");
    slashSounds[2] = audio->Load(L"slash_3.wav");
    footstepSounds[0] = audio->Load(L"footstep_1.wav");
    footstepSounds[1] = audio->Load(L"footstep_2.wav");
    footstepSounds[2] = audio->Load(L"footstep_3.wav");

    return PrepareFoxHair(device) && LoadSprite(idleTexture, device, L"hero_idle.png") &&
           LoadSprite(hurtGroundTexture, device, L"hero_hurt_ground.png") &&
           LoadSprite(hurtAirTexture, device, L"hero_hurt_air.png") &&
           LoadSprite(deathTexture, device, L"hero_death.png") &&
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
           LoadSprite(foxCombo, device, L"hero_fox_combo.png") &&
           LoadSprite(foxSpecial, device, L"hero_fox_special.png") &&
           LoadSprite(slashTexture, device, L"slash_vfx.png") &&
           dashEffects.Initialize(device) &&
           dust.Initialize(device);
}

void Player::Update(const Input& input, float deltaTime, Kunai& kunai, StaminaBar& stamina)
{
    if (state == State::Death)
    {
        dashEffects.Update(deltaTime);
        dust.Update(deltaTime);
        if (!IsOnGround() && deathFallTime < DeathFallLimit)
        {
            deathFallTime += deltaTime;
            ApplyGravity(deltaTime);
            return;
        }
        if (stateTime == 0.0f && deltaTime > 0.0f)
            PlaySound(deathSound, 0.52f);
        stateTime += deltaTime;
        return;
    }
    hairTime = awakened ? std::fmod(hairTime + deltaTime * (IsRunning() ? 1.7f : 1.f), .8f) : 0;
    backTime = std::max(0.0f, backTime - deltaTime);
    quickDrawTime = std::max(0.0f, quickDrawTime - deltaTime);
    invincibleTimer = std::max(0.0f, invincibleTimer - deltaTime);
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
    if (echoTime >= 0)
    {
        const float previous = echoTime;
        echoTime += deltaTime;
        if (previous < EchoDelay && echoTime >= EchoDelay)
        {
            echoPending = true;
            PlaySound(slashSounds[1], .56f, 1.25f);
        }
        if (echoTime >= .22f) echoTime = -1;
    }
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

    if (state == State::Hurt)
    {
        // 남은 거리의 차이만큼 이동해 프레임 속도와 무관하게 감속한다.
        const float before = 1.0f - stateTime / HurtDuration;
        stateTime = std::min(HurtDuration, stateTime + deltaTime);
        const float after = 1.0f - stateTime / HurtDuration;
        if (MoveBy(hurtDistance * (before * before - after * after), 0.0f).blockedX)
            hurtDistance = 0.0f;
        ApplyGravity(deltaTime);
        if (stateTime >= HurtDuration)
            ChangeState(IsOnGround() ? State::Idle : State::Air);
        return;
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
    UpdateMovement(input, deltaTime, stamina);
}

bool Player::TakeDamage(float damage, float attackerX)
{
    if (IsDead() || invincibleTimer > 0.0f || damage <= 0.0f)
    {
        return false;
    }
    health -= damage;
    health = std::max(0.0f, health);
    invincibleTimer = 1.0f;
    hurtInAir = !IsOnGround();
    if (attackerX != feetX)
        facingLeft = attackerX < feetX;
    hurtDistance = (facingLeft ? 1.0f : -1.0f) * (hurtInAir ? HurtAirDistance : HurtGroundDistance);
    if (velocityY < 0.0f)
        velocityY *= 0.25f;
    recoilSpeed = 0.0f;
    echoTime = -1;
    echoPending = false;
    attackQueued = attackBoxPending = slashActive = throwPending = false;
    dashAttackQueued = wallJumpQueued = false;
    PlaySound(hurtSound, 0.78f, IsDead() ? 0.8f : 1.0f);
    deathFallTime = 0.0f;
    ChangeState(IsDead() ? State::Death : State::Hurt);

    return true;
}

void Player::RecoverAwakeningHealth()
{
    if (!IsDead()) health = std::min(maxHealth,health + maxHealth*.5f);
}

float Player::GetHealthRatio() const
{
    return health / maxHealth;
}

bool Player::IsDead() const
{
    return health <= 0;
}

bool Player::DeathFinished() const
{
    return state == State::Death && stateTime >= DeathDuration;
}

void Player::BufferDashAttack()
{
    if (state == State::Dash && dashArrived && !executing && dashEnemySide != 0.0f)
        dashAttackQueued = true;
}

void Player::ForgetEnemy(const Enemy* enemy)
{
    if (backTarget == enemy)
        backTarget = nullptr;
    if (pendingAttackBox.backAttackTarget == enemy)
        pendingAttackBox.backAttackTarget = nullptr;
}

void Player::ResetSession()
{
    health = maxHealth;
    invincibleTimer = dodgeCooldown = 0;
    selectedKunai = KunaiKind::Normal;
    facingLeft = wallJumpQueued = false;
    dashEffects.Update(5.f);
    dust.Update(5.f);
}

void Player::BeginRecoil(float sourceX)
{
    EnterRoom(feetX,feetY);
    facingLeft = sourceX <= feetX;
    dashEffects.Update(5.f);
    dust.Update(5.f);
}

void Player::EnterRoom(float x, float y)
{
    if (IsDead())
    {
        health = maxHealth;
        invincibleTimer = 1.0f;
    }
    backTarget = pendingAttackBox.backAttackTarget = nullptr;
    backTime = 0.0f;
    quickDrawTime = 0.0f;
    airSlashUsed = false;
    dashAttackQueued = false;
    SetFeetPosition(x, y);
    echoTime = -1;
    echoPending = foxAttack = false;
    executing = executionPending = false;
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
    case State::Hurt:
    case State::Death:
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
void Player::PlaySound(Audio::SoundId sound, float volume, float pitch)
{
    if (audio)
    {
        audio->Play(sound, volume, pitch);
    }
}
