#include "Game/Enemies/Crow.h"
#include <algorithm>
#include <cmath>

namespace
{
    EnemyStats MakeCrowStats()
    {
        EnemyStats stats;
        stats.sizeScale = 1.0f;       // 주인공 크기 (큰 적은 탱커·호랑이·화공만)
        stats.maxHealth = 15;         // 약하다
        stats.bodyHalfWidth = 30.0f;
        stats.bodyHeight = 110.0f;
        stats.markForward = 0.0f;
        stats.markHeight = 150.0f;    // 머리 위
        stats.windupTime = 0.45f;     // 노려보기 (예고)
        stats.recoverTime = 0.6f;     // 다시 올라가는 시간 = 칼로 벨 기회
        stats.attackCooldown = 1.2f;
        return stats;
    }

    // 맴돌기 (세계 픽셀)
    constexpr float NoticeRange = 450.0f;        // 주인공이 가로로 이 안에 오면 다가온다
    constexpr float HoverHeight = 150.0f;        // 주인공 발보다 이만큼 위 (칼 최고 높이 약 130보다 높게)
    constexpr float HoverSide = 120.0f;          // 옆에 떠서 대각선으로 내리꽂는다
    constexpr float FlySpeed = 160.0f;
    constexpr float DiveReadyDistance = 30.0f;   // 맴돌 자리에 이만큼 가까우면 예고 시작
    constexpr float BobHeight = 6.0f;            // 위아래 살랑임
    constexpr float BobSpeed = 3.0f;             // 라디안/초
    // 순찰 비행 (주인공이 멀 때)
    constexpr float PatrolRange = 120.0f;        // 처음 자리에서 좌우로 이만큼까지
    constexpr float PatrolSpeed = 70.0f;         // 맴돌기보다 느긋하게
    constexpr float PatrolBobHeight = 12.0f;     // 날갯짓에 맞춰 크게 오르내린다
    // 내리꽂기
    constexpr float DiveSpeed = 520.0f;
    constexpr float DiveMaxTime = 0.8f;          // 땅에 안 닿아도 이 시간이 지나면 멈춘다
    constexpr float DiveHitRange = 50.0f;        // 주인공 몸 가운데에 이만큼 가까우면 공격 상자
    constexpr float PlayerCenterHeight = 40.0f;  // 주인공 발 → 몸 가운데 (조준점)
    // 올라가기
    constexpr float RiseSpeed = 180.0f;
}

Crow::Crow(const EnemyResources& resources) : Enemy(resources, resources.crow, MakeCrowStats())
{
}

void Crow::UpdateBehavior(float deltaTime, float targetX, float targetY)
{
    warningX = targetX;
    warningY = targetY - PlayerCenterHeight;
    bobTime += deltaTime;
    AnimateWalk(deltaTime * 1.6f);

    switch (GetState())
    {
    case State::Patrol:
        UpdateHover(deltaTime, targetX, targetY);
        break;
    case State::Windup:
        if (GetStateTime() >= stats.windupTime)
        {
            // 예고가 끝나는 순간의 주인공 몸 가운데를 겨눈다 (그 뒤에 피하면 빗나간다)
            const float dx = targetX - feetX;
            const float dy = (targetY - PlayerCenterHeight) - feetY;
            const float length = std::max(0.001f, std::sqrt(dx * dx + dy * dy));
            diveDirX = dx / length;
            diveDirY = dy / length;
            facingLeft = dx < 0.0f;
            hitThisDive = false;
            ChangeState(State::Strike);
        }
        break;
    case State::Strike:
        UpdateDive(deltaTime, targetX, targetY);
        break;
    case State::Recover:
        // 위로 날아 올라간다. 시간이 차면 맴돌기로 돌아가고 쿨타임을 건다.
        MoveBy(0.0f, -RiseSpeed * deltaTime);
        if (GetStateTime() >= stats.recoverTime)
        {
            ChangeState(State::Patrol);
            StartAttackCooldown();
        }
        break;
    }
}

void Crow::Draw(SpriteRenderer& renderer) const
{
    Enemy::Draw(renderer);
    if (IsDead() || GetState() != State::Windup)
        return;
    const float dx = warningX - feetX, dy = warningY - feetY;
    const float angle = std::atan2(dy, dx);
    const float length = std::min(120.0f, std::hypot(dx, dy));
    DrawCue(renderer, Cue::Direction, feetX + std::cos(angle)*length*.5f,
            feetY + std::sin(angle)*length*.5f, length, 20, angle);
    const bool diving = GetStateTime() >= stats.windupTime*.5f;
    DrawCue(renderer, Cue::Glint, feetX + (facingLeft ? -1 : 1)*(diving ? 20.0f : 24.0f),
            feetY - (diving ? 40.0f : 53.0f), 36, 17);
}

void Crow::UpdateHover(float deltaTime, float targetX, float targetY)
{
    if (!homeSet)
    {
        homeX = feetX;
        homeY = feetY;
        homeSet = true;
    }
    if (std::fabs(targetX - feetX) > NoticeRange)
    {
        UpdatePatrolFlight(deltaTime);
        return;
    }

    const float hoverX = targetX + (feetX > targetX ? HoverSide : -HoverSide);
    const float hoverY = targetY - HoverHeight + std::sin(bobTime * BobSpeed) * BobHeight;

    const float dx = hoverX - feetX;
    const float dy = hoverY - feetY;
    const float distance = std::sqrt(dx * dx + dy * dy);
    const float step = std::min(FlySpeed * deltaTime, distance);

    if (distance > 0.001f)
    {
        MoveBy(dx / distance * step, dy / distance * step);
    }
    facingLeft = targetX < feetX;
    if (IsAttackReady() && distance < DiveReadyDistance)
    {
        ChangeState(State::Windup);
    }
}

void Crow::UpdateDive(float deltaTime, float targetX, float targetY)
{
    const MoveResult result = MoveBy(diveDirX * DiveSpeed * deltaTime, diveDirY * DiveSpeed * deltaTime);

    // 주인공 몸 가운데에 가까워지면 공격 상자를 한 번만 낸다. 맞았는지는 Combat이 본다.
    const float dx = targetX - feetX;
    const float dy = (targetY - PlayerCenterHeight) - (feetY - bodyHeight * 0.5f);
    if (!hitThisDive && std::fabs(dx) < DiveHitRange && std::fabs(dy) < DiveHitRange)
    {
        AttackBox box;
        box.left = feetX - bodyHalfWidth;
        box.right = feetX + bodyHalfWidth;
        box.top = feetY - bodyHeight;
        box.bottom = feetY;
        SetAttackBox(box);
        hitThisDive = true;
    }

    // 땅·벽에 닿았거나 너무 오래 내리꽂았으면 올라가기
    if (result.blockedX || result.blockedY || GetStateTime() >= DiveMaxTime)
    {
        ChangeState(State::Recover);
    }
}

void Crow::UpdatePatrolFlight(float deltaTime)
{
    // 순찰 범위 끝을 넘었으면 처음 자리 쪽으로 돌아선다.
    if (feetX < homeX - PatrolRange)
    {
        facingLeft = false;
    }
    else if (feetX > homeX + PatrolRange)
    {
        facingLeft = true;
    }

    // 높이는 처음 자리 + 살랑임. 내리꽂고 올라온 뒤에도 천천히 이 높이로 돌아온다.
    const float wantY = homeY + std::sin(bobTime * BobSpeed) * PatrolBobHeight;
    const float maxStepY = FlySpeed * deltaTime;
    const float moveY = std::max(-maxStepY, std::min(wantY - feetY, maxStepY));
    const float moveX = (facingLeft ? -PatrolSpeed : PatrolSpeed) * deltaTime;

    const MoveResult result = MoveBy(moveX, moveY);
    if (result.blockedX)
    {
        facingLeft = !facingLeft;  // 벽에 막히면 돌아선다
    }
}
