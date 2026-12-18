#include "Game/Enemies/InkRaider.h"
#include "Game/World/Level.h"
#include <cmath>

namespace
{
    constexpr float Radius = 130.0f;
    constexpr float BurstTime = 0.40f; // 기본 소멸 시트가 끝날 때까지 폭발로 대체
    constexpr float Interval = 0.19f;
    constexpr float ImpactTime = 0.22f;
    UvRect Frame(int n) { return {0.25f * std::min(n, 3), 0, 0.25f, 1}; }

    EnemyStats RaiderStats(EnemyType kind)
    {
        EnemyStats s;
        s.maxHealth = kind == EnemyType::Bomber ? 10 : kind == EnemyType::Shaman ? 40 : 25;
        s.walkSpeed = kind == EnemyType::Bomber ? 320.0f : 52.0f;
        s.windupTime = kind == EnemyType::Bomber ? 0.90f : 0.68f;
        s.attackCooldown = kind == EnemyType::Shaman ? 1.8f : 1.3f;
        s.attackRangeX = 0.0f;  // 부모 순찰이 할퀴기 예고를 시작하지 않게 (공격은 InkRaider가 고른다)
        if (kind == EnemyType::Bomber)
        {
            s.bodyHalfWidth = 32;
            s.bodyHeight = 57;
            s.markHeight = 100;
        }
        return s;
    }
}

InkRaider::InkRaider(const EnemyResources& r, EnemyType type, const EnemyList& list)
    : Enemy(r, type == EnemyType::Archer ? r.archer : type == EnemyType::Shaman ? r.shaman : r.meokgwi, RaiderStats(type)),
      kind(type), room(list) {}

void InkRaider::Update(float dt, float x, float y)
{
    explosion = std::max(0.0f, explosion - dt);
    Enemy::Update(dt, x, y);
    if (IsDead() || kind == EnemyType::Bomber)
        return;
    const float radius = kind == EnemyType::Archer ? 5.0f : 10.0f;
    for (auto& shot : shots)
    {
        shot.impact = std::max(0.0f, shot.impact - dt);
        if (!shot.active)
            continue;
        shot.age += dt;
        const int steps = 1 + static_cast<int>(std::hypot(shot.vx, shot.vy) * dt / 4);
        for (int i = 0; i < steps; ++i)
        {
            shot.x += shot.vx * dt / steps;
            shot.y += shot.vy * dt / steps;
            const bool blocked = level->IsSolidAt(shot.x, shot.y);
            const bool hit = std::abs(x - shot.x) <= radius + 10 && std::abs(y - 31 - shot.y) <= radius + 31;
            if (!blocked && !hit && shot.age < 2.5f)
                continue;
            if (hit && !blocked)
                SetAttackBox({shot.x-radius, shot.y-radius, shot.x+radius, shot.y+radius});
            shot.active = false;
            shot.impact = ImpactTime;
            break;
        }
    }
}

void InkRaider::Launch(int index, float x, float y)
{
    Shot& shot = shots[index];
    shot = Shot{};
    shot.x = feetX + (facingLeft ? -25 : 25);
    shot.y = feetY - (kind == EnemyType::Archer ? 38 : 68);
    if (level->IsPathBlocked(feetX, shot.y, shot.x, shot.y))
        return;
    const float dx = x - shot.x, dy = y - shot.y;
    const float speed = kind == EnemyType::Archer ? 820.0f : 365.0f;
    const float ratio = speed / std::max(1.0f, std::hypot(dx, dy));
    shot.vx = dx * ratio;
    shot.vy = dy * ratio;
    shot.active = true;
}

void InkRaider::Detonate(float x, float y)
{
    const float cy = feetY - 20;
    const auto inside = [&](float tx, float ty)
    {
        return std::hypot(tx - feetX, ty - cy) <= Radius && !level->IsPathBlocked(feetX, cy, tx, ty);
    };
    if (inside(x, y - 31))
        SetAttackBox({feetX - Radius, cy - Radius, feetX + Radius, cy + Radius});
    for (const auto& target : room)
    {
        if (target.get() != this && !target->IsDead() &&
            inside(target->GetFeetX(), target->GetFeetY() - target->GetBodyHeight() * 0.5f))
            target->TakeDamage(30, feetX, DamageSource::EnemyExplosion);
    }
    PlaySound(resources.guardBreakSound, 0.75f);
    explosion = BurstTime;
    BeginDissolve();
}

void InkRaider::UpdateBehavior(float dt, float x, float y)
{
    const float time = GetStateTime();
    const float dist = std::abs(x - feetX);
    const float dir = x < feetX ? -1.0f : 1.0f;
    switch (GetState())
    {
    case State::Patrol:
    {
        const bool bomb = kind == EnemyType::Bomber;
        const float originY = feetY - (bomb ? 20 : kind == EnemyType::Archer ? 38 : 68);
        const bool visible = dist < (bomb ? 430 : 620) && std::abs(y-feetY) < (bomb ? 105 : 320)
            && !level->IsPathBlocked(feetX, originY, x, y-31);
        // 궁수·주술사는 주인공이 안 보이면 졸개처럼 순찰한다 (벽·낭떠러지에서 뒤돈다).
        if (!bomb && !visible)
        {
            Enemy::UpdateBehavior(dt, x, y);
            return;
        }
        facingLeft = dir < 0;
        if (bomb)
        {
            if (!visible) { chasing = false; alert = 0; return; }
            if (!chasing) { chasing = true; alert = 0.28f; }
            if (alert > 0) { alert -= dt; return; }
            if (dist < 72 && IsOnGround() && IsAttackReady())
            {
                ChangeState(State::Windup);
                return;
            }
        }
        else if (visible && IsAttackReady() && IsOnGround())
        {
            aimX = x;
            aimY = y - 31;
            fired = 0;
            ChangeState(State::Windup);
            return;
        }
        const bool move = bomb ? dist > 42 : visible && dist > 370;
        if (move && level->IsSolidAt(feetX + dir * (bodyHalfWidth + 5), feetY + 2))
            MoveBy(dir * stats.walkSpeed * dt, 0);
        if (move || kind == EnemyType::Shaman)
            AnimateWalk(dt * (bomb ? 1.7f : 1.0f));
        break;
    }
    case State::Windup:
        if (time < stats.windupTime)
            return;
        if (kind == EnemyType::Bomber) { Detonate(x, y); return; }
        ChangeState(State::Strike);
        Launch(fired++, aimX, aimY);
        break;
    case State::Strike:
        if (kind == EnemyType::Shaman && fired < 3 && time >= fired * Interval)
        {
            facingLeft = x < feetX;
            Launch(fired++, x, y - 31);
        }
        if (time >= (kind == EnemyType::Shaman ? 3 * Interval : stats.strikeTime))
            ChangeState(State::Recover);
        break;
    case State::Recover:
        if (time >= stats.recoverTime)
        {
            StartAttackCooldown();
            ChangeState(State::Patrol);
        }
        break;
    }
}

bool InkRaider::GetOverrideFrame(const Texture*& texture, UvRect& uv) const
{
    if (kind == EnemyType::Bomber)
    {
        if (GetState() == State::Windup)
            uv = Frame(static_cast<int>(4 * GetStateTime() / stats.windupTime));
        else if (alert > 0)
        {
            texture = &resources.alertGwi;
            uv = Frame(static_cast<int>((0.28f-alert) / 0.07f));
        }
        else if (!chasing)
        {
            texture = &resources.idleGwi;
            uv = Frame(static_cast<int>(GetStateTime() * 5) % 4);
        }
    }
    if (kind == EnemyType::Shaman && GetState() != State::Patrol)
        uv = Frame(fired);
    return true;
}

void InkRaider::Draw(SpriteRenderer& renderer) const
{
    if (explosion > 0)
    {
        const float t = 1 - explosion / BurstTime;
        if (t < 0.65f)
            renderer.Draw(resources.explodeGwi, feetX-64, feetY-117, 128, 128, !facingLeft, Frame(1 + int(t*4)));
        renderer.Draw(resources.burstGwi, feetX-130, feetY-150, 260, 260, false, Frame(int(t*4)));
        return;
    }
    if (!IsDead() && kind == EnemyType::Bomber && GetState() == State::Windup)
        DrawCue(renderer, Cue::Pool, feetX, feetY - 2, Radius * 2, 52);
    Enemy::Draw(renderer);
    if (IsDead())
        return;
    if (GetState() == State::Windup)
    {
        if (kind == EnemyType::Shaman)
        {
            // 시전 첫 칸에 그려진 세 구체를 아래부터 차례로 밝힌다.
            constexpr float offset[] = {50, 39, 26};
            constexpr float height[] = {108, 122, 131};
            const float progress = GetStateTime() / stats.windupTime;
            for (int i = 0; i < 3; ++i)
            {
                if (progress < i * .29f)
                    continue;
                const float size = 14 + 9 * std::min(1.0f, (progress - i*.29f)*4);
                DrawCue(renderer, Cue::Ember, feetX + (facingLeft ? -1 : 1)*offset[i]*GetScale(),
                        feetY-height[i]*GetScale(), size, size);
            }
        }
        if (kind == EnemyType::Bomber)
        {
            const int frame = std::min(3, int(4 * GetStateTime()/stats.windupTime));
            constexpr float coreHeight[] = {28, 30, 35, 40};
            DrawCue(renderer, Cue::Glint, feetX + (facingLeft ? 5 : -5),
                    feetY - coreHeight[frame]*GetScale(), 32, 24);
        }
        if (kind == EnemyType::Archer)
        {
            const float sx = feetX + (facingLeft ? -25 : 25), sy = feetY - 38;
            const float dx = aimX-sx, dy = aimY-sy, length = std::hypot(dx,dy);
            DrawCue(renderer, Cue::Sight, sx+dx*.5f, sy+dy*.5f, length, 9, std::atan2(dy,dx));
            DrawCue(renderer, Cue::Glint, sx, sy, 32, 28);
        }
    }
    for (const auto& s : shots)
    {
        const bool arrow = kind == EnemyType::Archer;
        if (s.active)
        {
            const float w = arrow ? 72.0f : 48.0f, h = arrow ? 24.0f : 48.0f;
            const float angle = std::atan2(s.vy, std::abs(s.vx)) * (s.vx < 0 ? -1 : 1);
            renderer.Draw(arrow ? resources.arrow : resources.orb, s.x-w/2, s.y-h/2, w,h,s.vx>0,
                          Frame(int(s.age*16)%4), angle);
        }
        else if (s.impact > 0)
            renderer.Draw(arrow ? resources.arrowImpact : resources.orbBurst, s.x-48,s.y-48,96,96,
                          false,Frame(int(4*(1-s.impact/ImpactTime))));
    }
}
