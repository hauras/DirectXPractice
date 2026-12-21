#include "Game/Enemies/Enemy.h"
#include <algorithm>
#include <cmath>
#include "Core/Paths.h"
#include "Game/World/Level.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    // 매화 표식 (plum_mark.png, 32×32 칸 3개: 점 1·2·3개)
    constexpr int MaxMarks = 3;           // 쿠나이가 박힐 때마다 1개씩
    constexpr float MarkLifeTime = 5.0f;  // 마지막으로 쌓은 뒤 이 시간이 지나면 사라진다
    constexpr float MarkSize = 64.0f;     // 그림 한 칸(32)의 2배 (정수 배라 도트가 고르다)

    // 3개가 다 차면 진분홍으로 물들며 맥박처럼 진해졌다 옅어진다 ("이제 터뜨릴 때").
    // 그림을 한 색으로 꽉 덮으면 꽃 모양이 뭉개져서, 원래 색에 FullMarkFillMin~Max만큼만 섞는다.
    constexpr float FullMarkR = 1.0f;   // 진분홍 (#FF3D8B 쯤)
    constexpr float FullMarkG = 0.24f;
    constexpr float FullMarkB = 0.55f;
    constexpr float FullMarkFillMin = 0.45f;
    constexpr float FullMarkFillMax = 0.75f;
    constexpr float FullMarkPulsePerSecond = 2.0f;  // 1초에 맥박 2번

    // 사라지기 직전 이 시간(초) 동안은 깜빡여서 곧 없어진다는 걸 알린다.
    constexpr float MarkWarnTime = 1.0f;
    constexpr float MarkBlinkInterval = 0.1f;  // 보였다 → 안 보였다를 이 간격으로 번갈아

    constexpr float Pi = 3.14159265f;

    // 칼에 맞았을 때 (타 = 0, 1, 2). 1·2타는 거의 안 밀려서 3연타가 끊기지 않고, 3타만 크게 밀린다.
    constexpr float HitFlashTime = 0.08f;                         // 흰색 번쩍임
    constexpr float HitStaggerTime[3] = {0.25f, 0.25f, 0.4f};     // 멈칫 (걷지 못함)
    constexpr float HitKnockbackSpeed[3] = {90.0f, 90.0f, 480.0f}; // 밀려나기 시작하는 속도
    constexpr float KnockbackFriction = 1800.0f;                  // 밀리는 속도가 초당 이만큼 줄어든다
    // 밀리는 거리 = 속도² / (2 × 마찰). 1·2타 약 2px, 3타 약 64px
    constexpr float HitSoundVolume = 0.9f;

    constexpr float BurstFlashTime = 0.15f;      // 표식이 터질 때는 흰 번쩍임을 더 길게

    constexpr int HitDamage[3] = {10, 10, 15};
    constexpr int MarkBonusDamage[4] = {0, 8, 20, 45};

    // 할퀴기 공격
    // 공격 시작 거리·예고·공격·회복 시간·공격 상자 크기는 EnemyStats
    constexpr float AttackRangeY = 60.0f;   // 높이 차이가 이보다 크면 (다른 발판) 공격하지 않는다
    constexpr float InterruptCooldown = 0.8f;  // 예고 중에 맞아서 공격이 끊겼을 때

}

bool EnemyResources::Load(ID3D11Device* device, Audio& newAudio)
{
    audio = &newAudio;
    // 피격음: 맞을 때마다 차례로 바꿔 틀어서 같은 소리만 반복되지 않게 한다.
    hitSounds[0] = audio->Load(L"enemy_hit_1.wav");
    hitSounds[1] = audio->Load(L"enemy_hit_2.wav");
    hitSounds[2] = audio->Load(L"enemy_hit_3.wav");

    blockSound = audio->Load(L"shield_block.wav");
    guardBreakSound = audio->Load(L"hit_heavy.wav");

    const std::wstring folder = GetExecutableDirectory() + L"assets\\sprites\\";
    const std::wstring enemyFolder = folder + L"enemies\\";
    if (!grunt.walk.Load(device, folder + L"enemy_grunt_walk.png") ||
        !grunt.hurt.Load(device, enemyFolder + L"grunt_recoil.png") ||
        !LoadInkSprites(device, enemyFolder) ||
        !grunt.attack.Load(device, folder + L"enemy_grunt_attack.png") ||
        !grunt.dissolve.Load(device, folder + L"enemy_grunt_dissolve.png") ||
        !guardian.walk.Load(device, enemyFolder + L"ink_guardian_walk.png") ||
        !guardian.attack.Load(device, enemyFolder + L"ink_guardian_slash.png") ||
        !guardian.hurt.Load(device, enemyFolder + L"ink_guardian_hurt.png") ||
        !guardian.dissolve.Load(device, enemyFolder + L"ink_guardian_dissolve.png") ||
        !guardian.block.Load(device, enemyFolder + L"ink_guardian_block.png") ||
        !crow.walk.Load(device, enemyFolder + L"ink_crow_fly.png") ||           // 날기를 걷기 자리에
        !crow.attack.Load(device, enemyFolder + L"ink_crow_dive.png") ||        // 0·1 예고, 2 내리꽂기, 3 올라가기
        !crow.hurt.Load(device, enemyFolder + L"ink_crow_hurt.png") ||
        !crow.dissolve.Load(device, enemyFolder + L"ink_crow_dissolve.png") ||
        !ringTexture.Load(device, folder + L"fx_ring.png") ||
        !markTexture.Load(device, folder + L"plum_mark.png"))
    {
        fputs("[Enemy] Failed to load enemy sprites.\n", stderr);
        return false;
    }
    grunt.hurtFrames = 4;
    guardian.facesLeft = true;
    guardian.hurtFrames = 4;
    crow.facesLeft = true;  // 까마귀 그림도 왼쪽을 보고 그려져 있다
    crow.hurtFrames = 4;
    return true;
}

Enemy::Enemy(const EnemyResources& resources, const EnemySprites& sprites, const EnemyStats& stats)
    : resources(resources), sprites(sprites), stats(stats)
{
    // 요괴는 처음에 왼쪽(주인공 쪽)을 본다.
    facingLeft = true;
    bodyHalfWidth = stats.bodyHalfWidth * GetScale();  // 그림 기준 × 그리기 배율
    bodyHeight = stats.bodyHeight * GetScale();
    health = stats.maxHealth;
}

void Enemy::PlaySound(Audio::SoundId sound, float volume) const
{
    if (resources.audio)
    {
        resources.audio->Play(sound, volume);
    }
}

bool Enemy::Overlaps(float left, float top, float right, float bottom) const
{
    // 쓰러지는 중에는 몸이 없는 것으로 친다. (칼·쿠나이·밀어내기가 모두 이 함수를 쓴다)
    if (IsDead())
    {
        return false;
    }

    // 두 사각형이 겹치려면 가로로도, 세로로도 서로 걸쳐 있어야 한다.
    const float bodyLeft = feetX - bodyHalfWidth;
    const float bodyRight = feetX + bodyHalfWidth;
    const float bodyTop = feetY - bodyHeight;
    const float bodyBottom = feetY;
    return left <= bodyRight && right >= bodyLeft && top <= bodyBottom && bottom >= bodyTop;
}

void Enemy::PushOutOf(float left, float top, float right, float bottom)
{
    if (!Overlaps(left, top, right, bottom))
    {
        return;
    }
    // 상자 가운데보다 오른쪽에 있으면 상자 오른쪽 밖으로, 아니면 왼쪽 밖으로 간다.
    // MoveBy로 움직이므로 벽에 붙어 있으면 더 밀리지 않는다.
    const float centerX = (left + right) * 0.5f;
    const float targetX = feetX >= centerX ? right + bodyHalfWidth : left - bodyHalfWidth;
    MoveBy(targetX - feetX, 0.0f);
}

bool Enemy::ExecuteFrom(float x)
{
    if (!CanExecute() || BlocksAttackFrom(x) || (x > feetX) != facingLeft) return false;
    TakeDamage(health,x);
    return IsDead();
}

int Enemy::TakeHit(int hit, float attackerX, bool backAttack)
{
    if (IsDamageLocked()) return 0;
    if (IsDead())
    {
        return 0;
    }
    hit = std::max(0, std::min(hit, 2));
    ReactToHit(hit, attackerX);

    // 표식이 있을 때만 터뜨린다.
    const int popped = markCount;
    if (popped > 0)
    {
        flashTime = BurstFlashTime;
        markCount = 0;
        markTime = 0.0f;
    }

    // 피해 = 타 피해 + 터진 표식 추가 피해
    const int damage = HitDamage[hit] + MarkBonusDamage[popped];
    ApplyDamage(backAttack ? (damage * 3 + 1) / 2 : damage, DamageSource::Player);
    return popped;
}

void Enemy::Update(float deltaTime, float targetX, float targetY)
{
    // 중력 (나는 적은 받지 않는다)
    if (UsesGravity())
    {
        ApplyGravity(deltaTime);
    }

    if (IsDead())
    {
        dissolveAnimation.Update(deltaTime);
        return;
    }
    flashTime = std::max(0.0f, flashTime - deltaTime);
    turnLock = std::max(0.0f, turnLock - deltaTime);
    attackCooldown = std::max(0.0f, attackCooldown - deltaTime);

    // 맞은 직후: 걷지 않고 밀려나기만 한다. 밀리는 속도는 마찰로 점점 줄어든다.
    if (staggerTime > 0.0f)
    {
        staggerTime -= deltaTime;
        MoveBy(knockbackSpeed * deltaTime, 0.0f);
        const float slow = KnockbackFriction * deltaTime;
        knockbackSpeed = knockbackSpeed > 0.0f ? std::max(0.0f, knockbackSpeed - slow)
                                               : std::min(0.0f, knockbackSpeed + slow);
        UpdateMarks(deltaTime);
        return;
    }

    // 이미 시작한 공격은 계속하고, 순찰로 돌아왔을 때만 잠시 뒤돌지 않는다.
    if (turnLock > 0 && state == State::Patrol)
    {
        UpdateMarks(deltaTime);
        return;
    }
    stateTime += deltaTime;
    UpdateBehavior(deltaTime, targetX, targetY);
    UpdateMarks(deltaTime);
}

void Enemy::UpdateBehavior(float deltaTime, float targetX, float targetY)
{
    if (state == State::Patrol)
    {
        UpdatePatrol(deltaTime, targetX, targetY);
    }
    else
    {
        UpdateAttack(deltaTime);
    }
}

void Enemy::UpdatePatrol(float deltaTime, float targetX, float targetY)
{
    // 주인공이 가까이 있으면 그쪽을 보고 예고를 시작한다.
    // 등 뒤에 있으면 stats.turnDelay만큼 지나야 돌아본다 (졸개는 0이라 바로 돌아본다).
    // 방패 무사처럼 느린 적은 이 틈에 등을 칠 수 있다.
    const float dx = targetX - feetX;
    const bool sameFloor = std::fabs(targetY - feetY) <= AttackRangeY;
    const bool behind = facingLeft ? dx > 0.0f : dx < 0.0f;
    const float noticeRange = std::max(stats.attackRangeX, stats.chaseRange) * GetScale();
    if (sameFloor && behind && std::fabs(dx) <= noticeRange)
    {
        turnTime += deltaTime;
    }
    else
    {
        turnTime = 0.0f;
    }
    const bool canFace = !behind || turnTime >= stats.turnDelay;

    if (attackCooldown <= 0.0f && IsOnGround() && sameFloor && canFace &&
        std::fabs(dx) <= stats.attackRangeX * GetScale())
    {
        facingLeft = dx < 0.0f;
        turnTime = 0.0f;
        state = State::Windup;
        stateTime = 0.0f;
        return;
    }

    // 쫓아오는 적: 가까우면 순찰 대신 주인공 쪽으로 걷는다.
    if (stats.chaseRange > 0.0f && sameFloor && std::fabs(dx) <= stats.chaseRange * GetScale())
    {
        UpdateChase(deltaTime, targetX);
        return;
    }

    // 바라보는 쪽으로 걷는다. 왼쪽이면 -1, 오른쪽이면 +1
    const float dir = facingLeft ? -1.0f : 1.0f;
    const MoveResult result = MoveBy(stats.walkSpeed * deltaTime * dir, 0.0f);

    // 벽에 막혔으면 뒤돈다.
    if (result.blockedX)
    {
        facingLeft = !facingLeft;
    }
    // 땅에 서 있을 때만 낭떠러지를 본다. 발 앞 바로 아래가 비어 있으면 뒤돈다.
    //    (공중에서 보면 떨어지는 내내 "아래가 비었다"고 판단해 계속 뒤돌게 된다.)
    else if (level && IsOnGround())
    {
        const float checkX = feetX + dir * (bodyHalfWidth + 2.0f);
        const float checkY = feetY + 1.0f;
        if (!level->IsSolidAt(checkX, checkY))
        {
            facingLeft = !facingLeft;
        }
    }

    walkAnimation.Update(deltaTime);
}

void Enemy::UpdateChase(float deltaTime, float targetX)
{
    const float dx = targetX - feetX;
    const bool behind = facingLeft ? dx > 0.0f : dx < 0.0f;
    // 등 뒤면 제자리에서 버티다가 turnDelay가 지나면 돌아본다.
    if (behind)
    {
        if (turnTime >= stats.turnDelay)
        {
            facingLeft = !facingLeft;
            turnTime = 0.0f;
        }
        return;
    }
    // 이미 공격 거리 안이면 (다시 공격할 수 있을 때까지) 더 붙지 않고 버틴다.
    if (std::fabs(dx) <= stats.attackRangeX * GetScale() * 0.8f)
    {
        return;
    }
    // 발 앞이 낭떠러지면 쫓지 않고 멈춘다 (떨어지지 않게).
    const float dir = facingLeft ? -1.0f : 1.0f;
    if (level && IsOnGround() && !level->IsSolidAt(feetX + dir * (bodyHalfWidth + 2.0f), feetY + 1.0f))
    {
        return;
    }
    MoveBy(stats.walkSpeed * deltaTime * dir, 0.0f);
    walkAnimation.Update(deltaTime);
}

void Enemy::UpdateAttack(float deltaTime)
{

    if (state == State::Windup && stateTime >= stats.windupTime)
    {
        // 원이 닫혔다: 할퀸다. 상자는 이 순간 한 번만 만든다.
        state = State::Strike;
        stateTime = 0.0f;
        const float front = facingLeft ? -1.0f : 1.0f;
        const float nearX = feetX - front * stats.attackBack * GetScale();
        const float farX = feetX + front * stats.attackReach * GetScale();
        pendingAttackBox.left = std::min(nearX, farX);
        pendingAttackBox.right = std::max(nearX, farX);
        pendingAttackBox.top = feetY - stats.attackHeight * GetScale();
        pendingAttackBox.bottom = feetY;
        attackBoxPending = true;
    }
    else if (state == State::Strike && stateTime >= stats.strikeTime)
    {
        state = State::Recover;
        stateTime = 0.0f;
    }
    else if (state == State::Recover && stateTime >= stats.recoverTime)
    {
        state = State::Patrol;
        stateTime = 0.0f;
        attackCooldown = stats.attackCooldown;
    }
}

void Enemy::TakeDamage(int damage, float attackerX, DamageSource source)
{
    if (IsDamageLocked()) return;
    if (IsDead())
    {
        return;
    }
    ReactToHit(0, attackerX);  // 1타만큼 살짝 멈칫·밀림
    ApplyDamage(damage,source);
}

void Enemy::ApplyDamage(int damage, DamageSource source)
{
    const int dealt = DamageTaken(damage,health);
    if (dealt <= 0) return;
    health -= dealt;
    if (source != DamageSource::Player) return;
    ++pendingHits;
    pendingKill = IsDead();
}

void Enemy::ReactToHit(int hit, float attackerX)
{
    flashTime = 0.5f * HitFlashTime;
    PlaySound(resources.hitSounds[nextHitSound], HitSoundVolume);
    nextHitSound = (nextHitSound + 1) % 3;
    // 보스의 공격 예고와 돌진은 일반 연타로 무한히 끊을 수 없다.
    if (IsBoss())
        return;
    Stagger(HitStaggerTime[hit], HitKnockbackSpeed[hit], attackerX);
}

void Enemy::Stagger(float time, float knockback, float attackerX)
{
    staggerTime = time;
    staggerLength = time;
    turnTime = 0.0f;  // 맞으면 돌아보기도 처음부터 다시 (등 뒤 연타가 끊기지 않게)
    const float away = feetX >= attackerX ? 1.0f : -1.0f;
    knockbackSpeed = away * knockback;

    // 예고나 할퀴기 중에 맞으면 공격이 끊긴다 (먼저 때리면 이긴다).
    if (state == State::Windup || state == State::Strike)
    {
        attackCooldown = InterruptCooldown;
    }
    state = State::Patrol;
    stateTime = 0.0f;
    attackBoxPending = false;  // 할퀴는 순간에 맞았으면 그 할퀴기 상자도 없앤다
}

void Enemy::UpdateMarks(float deltaTime)
{
    if (markCount > 0)
    {
        markTime -= deltaTime;
        if (markTime < 0.0f)
        {
            markCount = 0;
        }
    }

    // 3개가 찬 동안만 맥박 시계를 돌린다. (Draw는 const라 여기서 올린다)
    markPulseTime = markCount >= MaxMarks ? markPulseTime + deltaTime : 0.0f;
}

void Enemy::DrawCue(SpriteRenderer& renderer, Cue cue, float x, float y, float w, float h,
                    float rotation, bool flip) const
{
    SpriteTint tint;
    tint.cue = cue;
    tint.progress = GetStateTime() / stats.windupTime;
    renderer.Draw(resources.aimLine, x-w*.5f, y-h*.5f, w, h, flip, {}, rotation, tint);
}

void Enemy::DrawGruntRise(SpriteRenderer& renderer, const Texture& sheet, int frame) const
{
    const float size = sheet.GetHeight() * GetScale();
    const float x = std::round(feetX - size * .5f);
    const float y = std::round(feetY - size + 16.f * GetScale());
    renderer.Draw(sheet, x, y, size, size, facingLeft, {frame / 6.f, 0, 1.f / 6.f, 1});
}

void Enemy::Draw(SpriteRenderer& spriteRenderer) const
{
    // 그림이 왼쪽을 보고 그려졌으면 뒤집기를 거꾸로: 왼쪽을 볼 때 그대로, 오른쪽을 볼 때 뒤집는다.
    bool flip = facingLeft != sprites.facesLeft;
    const float cell = static_cast<float>(sprites.walk.GetHeight());
    const float size = cell * GetScale();
    const float x0 = std::round(feetX - size * 0.5f);
    const float y0 = std::round(feetY - (cell - 16.0f) * GetScale());
    if (IsDead())
    {
        spriteRenderer.SetSmooth(true);  // 정수 배가 아닌 크기로 줄여 그리므로
        spriteRenderer.Draw(sprites.dissolve, x0, y0, size, size, flip, dissolveAnimation.GetUvRect());
        spriteRenderer.SetSmooth(false);
        return;
    }
    // 맞은 순간에는 몸 전체를 흰색으로 칠한다 (모양은 그대로, 색만 흰 실루엣).
    // DrawFrame은 색을 받지 않아서 같은 계산으로 직접 그린다.
    SpriteTint bodyTint;
    bodyTint.enemyRim = 0.78f;
    if (flashTime > 0.0f)
    {
        bodyTint.fill = 0.72f * std::min(1.0f, flashTime / 0.04f);
    }
    // 공격 중이면 할퀴기 그림의 칸을 고른다: 예고 앞 절반 0, 뒤 절반 1, 할퀴기 2, 회복 3
    const Texture* bodyTexture = &sprites.walk;
    UvRect bodyUv = walkAnimation.GetUvRect();
    if (staggerTime > 0.0f && sprites.hurtFrames > 0)
    {
        // 맞는 그림이 있으면 멈칫하는 동안 처음부터 끝까지 한 번 넘긴다.
        const float progress = 1.0f - staggerTime / std::max(staggerLength, 0.001f);  // 0 → 1
        const int frame = std::min(sprites.hurtFrames - 1, static_cast<int>(progress * sprites.hurtFrames));
        const float width = 1.0f / static_cast<float>(sprites.hurtFrames);
        bodyTexture = &sprites.hurt;
        bodyUv = UvRect{static_cast<float>(frame) * width, 0.0f, width, 1.0f};
    }
    else if (state != State::Patrol)
    {
        int frame = 3;
        if (state == State::Windup)
        {
            frame = stateTime < stats.windupTime * 0.5f ? 0 : 1;
        }
        else if (state == State::Strike)
        {
            frame = 2;
        }
        bodyTexture = &sprites.attack;
        bodyUv = UvRect{static_cast<float>(frame) / 4.0f, 0.0f, 0.25f, 1.0f};
    }
    if (!IsStaggered())
        GetOverrideFrame(bodyTexture, bodyUv);
    // 화공의 특수 시트는 기본 시트와 반대 방향으로 그려졌다.
    if (bodyTexture == &resources.paint || bodyTexture == &resources.phase ||
        bodyTexture == &resources.appear || bodyTexture == &resources.vanish)
        flip = !facingLeft;
    spriteRenderer.SetSmooth(true);  // 정수 배가 아닌 크기로 줄여 그리므로
    if (!DrawCustomBody(spriteRenderer, bodyTint))
        spriteRenderer.Draw(*bodyTexture, x0, y0, size, size, flip, bodyUv, 0.0f, bodyTint);
    spriteRenderer.SetSmooth(false);

    if (state == State::Windup)
    {
        if (&sprites == &resources.guardian)
        {
            const bool raised = stateTime >= stats.windupTime * .5f;
            const float dx = (facingLeft ? -1.0f : 1.0f) * GetScale();
            // 검을 내린 첫 자세와 머리 위로 든 두 번째 자세의 칼끝.
            const float tipX = feetX + dx * (raised ? 5 : -53);
            const float tipY = feetY - GetScale() * (raised ? 108 : 5);
            const float gripX = feetX - dx * (raised ? 26 : 27);
            const float gripY = feetY - GetScale() * (raised ? 87 : 26);
            DrawCue(spriteRenderer, Cue::Blade, (tipX+gripX)/2, (tipY+gripY)/2,
                    std::hypot(tipX-gripX,tipY-gripY), 11, std::atan2(tipY-gripY,tipX-gripX));
            DrawCue(spriteRenderer, Cue::Glint, tipX, tipY, 38, 20);
        }
        else if (&sprites == &resources.grunt)
        {
            const bool raised = stateTime >= stats.windupTime * .5f;
            const float dx = facingLeft ? -GetScale() : GetScale();
            DrawCue(spriteRenderer, Cue::Claws, feetX + dx*(raised ? 57 : 49),
                    feetY - GetScale()*(raised ? 33 : 28), 16, 14, 0, facingLeft);
            DrawCue(spriteRenderer, Cue::Glint, feetX + dx*(raised ? 47 : 44),
                    feetY - GetScale()*(raised ? 66 : 59), 56, 16);
        }
    }

    // 표식은 몸 위에 그린다. 쌓인 수에 맞는 칸(점 1·2·3개)을 고른다.
    if (markCount > 0)
    {
        // 사라지기 직전이면 깜빡인다: 남은 시간을 간격으로 나눈 몫이 홀수인 동안은 그리지 않는다.
        if (markTime < MarkWarnTime && static_cast<int>(markTime / MarkBlinkInterval) % 2 == 1)
        {
            return;
        }

        const UvRect uv{static_cast<float>(markCount - 1) / 3.0f, 0.0f, 1.0f / 3.0f, 1.0f};
        // Draw는 왼쪽 위를 받으므로, 표식 가운데(발 x, 머리 위)에서 크기의 절반만큼 왼쪽·위로 간다.
        const float forward = facingLeft ? -stats.markForward * GetScale() : stats.markForward * GetScale();  // 그림이 뒤집히면 앞쪽도 바뀐다
        const float x = feetX + forward - MarkSize * 0.5f;
        const float y = feetY - stats.markHeight * GetScale() - MarkSize * 0.5f;
        // 3개가 차면 진분홍을 섞는다. 섞는 양이 sin 곡선을 따라 Min ↔ Max를 오가서 맥박처럼 보인다.
        SpriteTint tint;  // 기본값 = 원래 색 그대로
        if (markCount >= MaxMarks)
        {
            const float wave = 0.5f + 0.5f * std::sin(markPulseTime * FullMarkPulsePerSecond * 2.0f * Pi);  // 0 ~ 1
            tint.r = FullMarkR;
            tint.g = FullMarkG;
            tint.b = FullMarkB;
            tint.fill = FullMarkFillMin + (FullMarkFillMax - FullMarkFillMin) * wave;
        }
        spriteRenderer.Draw(resources.markTexture, std::round(x), std::round(y), MarkSize, MarkSize, false, uv, 0.0f, tint);
    }
}

void Enemy::AddMark()
{
    if (IsDamageLocked()) return;
    markCount = std::min(MaxMarks, markCount + 1);
    markTime = MarkLifeTime;
}
