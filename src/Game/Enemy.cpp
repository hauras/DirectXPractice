#include "Game/Enemy.h"
#include <algorithm>
#include <cmath>
#include "Core/Paths.h"
#include "Game/Level.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    constexpr float WalkSpeed = 60.0f;  // 순찰 속도 (픽셀/초). 주인공(400)보다 훨씬 느리다

    // 매화 표식 (plum_mark.png = 시안 kunai-plum-mark.png, 32×32 칸 3개: 점 1·2·3개)
    constexpr int MaxMarks = 3;           // 쿠나이를 박을 때마다 1개씩, 3개까지 쌓인다
    constexpr float MarkLifeTime = 5.0f;  // 마지막으로 쌓은 뒤 이 시간(초)이 지나면 사라진다
    constexpr float MarkSize = 64.0f;     // 그릴 크기. 그림 한 칸(32)을 2배로 키운다 (정수 배라 도트가 고르게 커진다)
    // 표식 가운데 자리 (발 기준). 요괴 그림은 앞으로 숙여서 몸 전체의 가운데가 발보다 약 10px 앞에 있고,
    // 뿔·가시 끝은 발에서 약 108px 위까지 올라간다 (충돌용 bodyHeight 88보다 높다).
    // 그래서 그림 가운데 위에 오게 앞으로 10, 점 줄이 가시 끝에서 8px 떨어지게 위로 140에 둔다.
    constexpr float MarkForward = 10.0f;
    constexpr float MarkHeight = 140.0f;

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
}

bool EnemyResources::Load(ID3D11Device* device, Audio& newAudio)
{
    audio = &newAudio;
    // 피격음: 맞을 때마다 차례로 바꿔 틀어서 같은 소리만 반복되지 않게 한다.
    hitSounds[0] = audio->Load(L"enemy_hit_1.wav");
    hitSounds[1] = audio->Load(L"enemy_hit_2.wav");
    hitSounds[2] = audio->Load(L"enemy_hit_3.wav");

    // 그림이 늘면 &&로 이어 붙인다.
    const std::wstring folder = GetExecutableDirectory() + L"assets\\sprites\\";
    if (!walkTexture.Load(device, folder + L"enemy_grunt_walk.png") ||
        !dissolveTexture.Load(device, folder + L"enemy_grunt_dissolve.png") ||
        !markTexture.Load(device, folder + L"plum_mark.png"))
    {
        fputs("[Enemy] Failed to load enemy sprites.\n", stderr);
        return false;
    }
    return true;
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

int Enemy::TakeHit(int hit, float attackerX)
{
    if (IsDead())
    {
        return 0;
    }
    hit = std::max(0, std::min(hit, 2));
    flashTime = HitFlashTime;
    staggerTime = HitStaggerTime[hit];
    const float away = feetX >= attackerX ? 1.0f : -1.0f;
    knockbackSpeed = away * HitKnockbackSpeed[hit];

    if (resources.audio)
    {
        resources.audio->Play(resources.hitSounds[nextHitSound], HitSoundVolume);
        nextHitSound = (nextHitSound + 1) % 3;
    }

    // 표식이 있을 때만 터뜨린다.
    const int popped = markCount;
    if (popped > 0)
    {
        flashTime = BurstFlashTime;
        markCount = 0;
        markTime = 0.0f;
    }

    // 피해 = 타 피해 + 터진 표식 추가 피해
    health -= HitDamage[hit] + MarkBonusDamage[popped];

    return popped;
}

void Enemy::Update(float deltaTime)
{
    // 1. 중력: 공중이면 떨어지고, 땅에 닿으면 멈춘다.
    ApplyGravity(deltaTime);

    if (IsDead())
    {
        dissolveAnimation.Update(deltaTime);
        return;
    }
    flashTime = std::max(0.0f, flashTime - deltaTime);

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

    // 2. 바라보는 쪽으로 걷는다. 왼쪽이면 -1, 오른쪽이면 +1
    const float dir = facingLeft ? -1.0f : 1.0f;
    const MoveResult result = MoveBy(WalkSpeed * deltaTime * dir, 0.0f);

    // 3. 벽에 막혔으면 뒤돈다.
    if (result.blockedX)
    {
        facingLeft = !facingLeft;
    }
    // 4. 땅에 서 있을 때만 낭떠러지를 본다. 발 앞 바로 아래가 비어 있으면 뒤돈다.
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

    UpdateMarks(deltaTime);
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

void Enemy::Draw(SpriteRenderer& spriteRenderer) const
{
    if (IsDead())
    {
        spriteRenderer.Draw(resources.dissolveTexture, std::round(feetX - PivotX), std::round(feetY - PivotY), FrameSize, FrameSize, facingLeft, dissolveAnimation.GetUvRect());
        return;
    }
    // 맞은 순간에는 몸 전체를 흰색으로 칠한다 (모양은 그대로, 색만 흰 실루엣).
    // DrawFrame은 색을 받지 않아서 같은 계산으로 직접 그린다.
    SpriteTint bodyTint;
    if (flashTime > 0.0f)
    {
        bodyTint.fill = 1.0f;  // r, g, b 기본값이 1 = 흰색
    }
    spriteRenderer.Draw(resources.walkTexture, std::round(feetX - PivotX), std::round(feetY - PivotY),
                        FrameSize, FrameSize, facingLeft, walkAnimation.GetUvRect(), 0.0f, bodyTint);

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
        const float forward = facingLeft ? -MarkForward : MarkForward;  // 그림이 뒤집히면 앞쪽도 바뀐다
        const float x = feetX + forward - MarkSize * 0.5f;
        const float y = feetY - MarkHeight - MarkSize * 0.5f;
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
    markCount = std::min(MaxMarks, markCount + 1);
    markTime = MarkLifeTime;
}
