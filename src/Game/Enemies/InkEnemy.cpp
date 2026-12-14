#include "Game/Enemies/InkEnemy.h"
#include "Game/World/Level.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <cmath>

namespace
{
    UvRect Frame(float progress)
    {
        const int index = std::min(3, std::max(0, static_cast<int>(progress * 4)));
        return {index * 0.25f, 0, 0.25f, 1};
    }

    EnemyStats Stats(char kind)
    {
        EnemyStats s;
        s.maxHealth = kind == 'S' ? 25 : 50;
        s.attackCooldown = 1.1f;
        s.windupTime = 0.6f;
        s.walkSpeed = 78;
        s.attackRangeX = 0.0f;  // 부모 순찰이 칼 공격 예고를 시작하지 않게 (공격은 InkEnemy가 고른다)
        if (kind == 'T' || kind == 'F')
        {
            const bool tiger = kind == 'T';
            s.maxHealth = tiger ? 210 : 300;
            s.sizeScale = tiger ? 1.8f : 1.45f;
            s.bodyHeight = tiger ? 95.0f : 178.0f;
            s.bodyHalfWidth = tiger ? 49.0f : 48.0f;
            s.markHeight = tiger ? 144.0f : 225.0f;
            s.walkSpeed = tiger ? 135.0f : 100.0f;
            s.attackCooldown = 0.65f;
            s.recoverTime = 0.55f;
        }
        return s;
    }
}

bool EnemyResources::LoadInkSprites(ID3D11Device* device, const std::wstring& folder)
{
    auto load = [&](Texture& texture, const std::wstring& name)
    {
        return texture.Load(device, folder + name + L".png");
    };
    auto body = [&](EnemySprites& set, const std::wstring& prefix, const wchar_t* attack, bool left,
                    const wchar_t* walk = L"walk")
    {
        set.facesLeft = left;
        set.hurtFrames = 4;
        return load(set.walk, prefix + walk) &&
               load(set.hurt, prefix + L"hurt") && load(set.attack, prefix + attack) &&
               load(set.dissolve, prefix + L"dissolve");
    };
    return body(spitter, L"ink_spitter_", L"throw", true) &&
           body(archer, L"ink_archer_", L"shoot", true) &&
           body(shaman, L"ink_shaman_", L"cast", true, L"glide") &&
           body(meokgwi, L"ink_meokgwi_", L"windup", true, L"run") &&
           load(arrow, L"ink_archer_arrow") && load(arrowImpact, L"ink_archer_impact") &&
           load(orb, L"ink_shaman_orb") && load(orbBurst, L"ink_shaman_burst") &&
           load(idleGwi, L"ink_meokgwi_idle") && load(alertGwi, L"ink_meokgwi_alert") &&
           load(explodeGwi, L"ink_meokgwi_explode") && load(burstGwi, L"ink_meokgwi_burst") &&
           load(aimLine, L"../ui_white") &&
           body(disciple, L"ink_disciple_", L"brush_sweep", true) &&
           body(tiger, L"ink_tiger_", L"swipe", true) &&
           body(painter, L"ink_painter_", L"brush_sweep", false, L"glide") &&
           load(summon, L"ink_disciple_summon") && load(tigerRise, L"ink_tiger_rise") &&
           load(roar, L"ink_tiger_roar") && load(pounce, L"ink_tiger_pounce") &&
           load(charge, L"ink_tiger_charge") && load(slam, L"ink_tiger_slam") &&
           load(wave, L"ink_tiger_shockwave") && load(inkstone, L"inkstone") &&
           load(appear, L"ink_painter_appear") && load(vanish, L"ink_painter_vanish") &&
           load(phase, L"ink_painter_phase") && load(paint, L"ink_painter_paint") &&
           load(stroke, L"ink_painter_stroke") && load(blob, L"ink_spitter_blob") &&
           load(splash, L"ink_spitter_splash");
}

InkEnemy::InkEnemy(const EnemyResources& r, char type)
    : Enemy(r, type == 'T' ? r.tiger : type == 'F' ? r.painter :
               type == 'S' ? r.spitter : r.disciple, Stats(type)), kind(type)
{
}

void InkEnemy::DrawEntrance(SpriteRenderer& renderer, float time) const
{
    // 소환 시트의 붓 끝과 먹물 웅덩이, 전투 첫 프레임의 발을 같은 좌표에 고정한다.
    auto pose = [&](const Texture& sheet, float t, float x, float scale, bool flip, float alpha)
    {
        const float cell = static_cast<float>(sheet.GetHeight());
        const float size = cell * scale;
        SpriteTint tint;
        tint.opacity = std::min(1.0f, std::max(0.0f, alpha));
        renderer.Draw(sheet, x - size * 0.5f, feetY - (cell - 16) * scale,
                      size, size, flip, Frame(t), 0, tint);
    };
    renderer.SetSmooth(true);
    // 포효와 봉인 파열 순간에 퍼지는 빛.
    const float pulse = time - (kind == 'T' ? 2.95f : 1.0f);
    if (pulse >= 0 && pulse < 0.58f)
    {
        const float u = pulse / 0.58f;
        const float size = 60 + 390 * u;
        const SpriteTint glow{0.72f, 0.35f, 1, 1, 0.85f * (1 - u)};
        renderer.SetAdditive(true);
        renderer.Draw(resources.ringTexture, feetX - size / 2, feetY - 82 - size / 2, size, size,
                      false, {}, 0, glow);
        renderer.SetAdditive(false);
    }
    if (kind == 'T')
    {
        const float brush = feetX + 140;
        if (time < 1.75f)
            pose(resources.summon, time / 1.45f, brush, 1.15f, true, 1);
        else if (time < 2.45f)
            pose(resources.disciple.dissolve, (time - 1.75f) / 0.7f, brush + 39, 1.15f, false, 1);
        if (time >= 1.08f && time < 2.48f)
            pose(resources.tigerRise, (time - 1.08f) / 1.4f, feetX, GetScale(), false, 1);
        if (time >= 2.48f)
            pose(resources.roar, (time - 2.48f) / 1.12f, feetX, GetScale(), false, 1);
    }
    else
    {
        if (time < 2.15f)
            pose(resources.inkstone, time / 1.95f, feetX, 0.63f, false, (2.15f - time) / 0.5f);
        if (time >= 1.65f)
            pose(resources.appear, (time - 1.65f) / 1.8f, feetX, GetScale(), false, (time - 1.65f) / 0.35f);
    }
    renderer.SetSmooth(false);
}

void InkEnemy::Update(float dt, float x, float y)
{
    Enemy::Update(dt, x, y);
    if (!IsDead())
        UpdateShot(dt, x, y);
}

void InkEnemy::UpdateBehavior(float dt, float x, float y)
{
    warningTargetX = x;
    const float t = GetStateTime();
    const float distance = std::abs(x - feetX);
    switch (GetState())
    {
    case State::Patrol:
    {
        // 투척병은 주인공이 안 보이면 졸개처럼 순찰한다 (벽·낭떠러지에서 뒤돈다).
        if (kind == 'S' && (distance > 490 || std::abs(y - feetY) > 175))
        {
            Enemy::UpdateBehavior(dt, x, y);
            return;
        }
        facingLeft = x < feetX;
        if (kind == 'D' && distance > 310)
            return;
        if (distance > 74 && kind != 'S')
        {
            const float step = facingLeft ? -1.0f : 1.0f;
            if (!level || level->IsSolidAt(feetX + step * (bodyHalfWidth + 3), feetY + 2))
            {
                MoveBy(stats.walkSpeed * step * dt, 0);
                AnimateWalk(dt);
            }
        }
        if (!IsAttackReady() || !IsOnGround() || shotActive || (kind == 'D' && distance > 78))
            return;
        if (kind == 'S')
            move = Move::Throw;
        else if (kind == 'D')
            move = Move::Sweep;
        else if (kind == 'T')
        {
            constexpr Move cycle[] = {Move::Charge, Move::Swipe, Move::Leap, Move::Slam};
            move = cycle[pattern++ % 4];
        }
        else if (!enraged && HealthRatio() <= 0.5f)
        {
            enraged = true;
            move = Move::Phase;
        }
        else
        {
            constexpr Move cycle[] = {Move::Paint, Move::Warp, Move::Sweep, Move::Paint};
            move = cycle[pattern++ % 4];
        }
        ChangeState(State::Windup);
        break;
    }
    case State::Windup:
        if (t >= stats.windupTime)
        {
            ChangeState(State::Strike);
            BeginStrike(x, y);
        }
        break;
    case State::Strike:
    {
        const bool travel = move == Move::Leap || move == Move::Charge;
        const float duration = travel || move == Move::Warp ? 0.48f : stats.strikeTime;
        if (travel)
        {
            MoveBy(stride * std::min(dt, duration - (t - dt)), 0);
            if (t >= duration)
                Melee(108, 66, 90);
        }
        if (t >= duration)
            ChangeState(State::Recover);
        break;
    }
    case State::Recover:
        if (t >= stats.recoverTime)
        {
            ChangeState(State::Patrol);
            StartAttackCooldown();
        }
        break;
    }
}

void InkEnemy::Melee(float forward, float back, float height)
{
    SetAttackBox({feetX - (facingLeft ? forward : back), feetY - height,
                  feetX + (facingLeft ? back : forward), feetY});
}

float InkEnemy::WarpDestination(float targetX) const
{
    const float dir = facingLeft ? -1.0f : 1.0f;
    const float x = std::min(level->GetWidth() - 112.0f, std::max(112.0f, targetX - dir * 145));
    if (level->IsSolidAt(x - bodyHalfWidth, feetY - 10) ||
        level->IsSolidAt(x + bodyHalfWidth, feetY - 10) ||
        level->IsSolidAt(x, feetY - bodyHeight * 0.5f) || !level->IsSolidAt(x, feetY + 2))
        return feetX;
    return x;
}

void InkEnemy::BeginStrike(float x, float y)
{
    const float dir = facingLeft ? -1.0f : 1.0f;
    switch (move)
    {
    case Move::Leap:
    case Move::Charge:
        stride = dir * std::min(880.0f, std::abs(x - feetX) / 0.48f);
        if (move == Move::Leap)
            velocityY = -465.0f;
        break;
    case Move::Warp:
    {
        feetX = WarpDestination(x);
        facingLeft = x < feetX;
        break;
    }
    case Move::Phase:
        PlaySound(resources.guardBreakSound, 0.8f);
        break;
    case Move::Paint:
    case Move::Throw:
    case Move::Slam:
        shotActive = true;
        shotTime = 0;
        shotX = feetX + dir * (IsBoss() ? 60 : 28);
        shotY = feetY - (kind == 'T' ? 24 : kind == 'F' ? 68 : 37);
        speedX = dir * (kind == 'T' ? 420 : enraged ? 545 : 345);
        speedY = kind == 'T' ? 0 : std::min(220.0f, std::max(-220.0f, (y - 35 - shotY) * std::abs(speedX) /
                                              std::max(80.0f, std::abs(x - shotX))));
        if (kind == 'T')
            PlaySound(resources.guardBreakSound, 0.8f);
        break;
    default:
        Melee(IsBoss() ? 135.0f : 82.0f, 16, IsBoss() ? 115.0f : 74.0f);
        break;
    }
}

void InkEnemy::UpdateShot(float dt, float x, float y)
{
    splash = std::max(0.0f, splash - dt);
    if (!shotActive)
        return;
    shotTime += dt;
    const float radius = kind == 'S' ? 10.0f : 22.0f;
    const int steps = static_cast<int>(std::abs(speedX) * dt / 8.0f) + 1;
    for (int i = 0; i < steps; ++i)
    {
        shotX += speedX * dt / steps;
        shotY += speedY * dt / steps;
        const bool wall = level && level->IsSolidAt(shotX, shotY);
        const bool contact = std::abs(shotX - x) <= radius + 10 && std::abs(shotY - y + 31) <= radius + 31;
        if (wall || contact || shotTime > 3.5f)
        {
            if (contact && !wall)
                SetAttackBox({shotX - radius, shotY - radius, shotX + radius, shotY + radius});
            shotActive = false;
            splash = 0.24f;
            break;
        }
    }
}

bool InkEnemy::GetOverrideFrame(const Texture*& texture, UvRect& uv) const
{
    if (GetState() == State::Patrol)
        return false;
    switch (move)
    {
    case Move::Charge: texture = &resources.charge; break;
    case Move::Leap: texture = &resources.pounce; break;
    case Move::Slam: texture = &resources.slam; break;
    case Move::Paint: texture = &resources.paint; break;
    case Move::Warp:
        texture = GetState() == State::Windup ? &resources.vanish : &resources.appear;
        uv = Frame(GetState() == State::Recover ? 1 : GetStateTime() /
                   (GetState() == State::Windup ? stats.windupTime : 0.48f));
        break;
    case Move::Phase:
        texture = &resources.phase;
        uv = Frame(GetState() == State::Windup ? GetStateTime() / stats.windupTime : 1);
        break;
    default: return false;
    }
    return true;
}

void InkEnemy::DrawWarning(SpriteRenderer& renderer) const
{
    const float dir = facingLeft ? -1.0f : 1.0f;
    const bool raised = GetStateTime() >= stats.windupTime * .5f;
    // 공격 시트의 첫 두 자세에 맞춘 발 기준 좌표.
    const auto spark = [&](float forward, float up, float size)
    {
        DrawCue(renderer, Cue::Glint, feetX + dir*forward*GetScale(), feetY-up*GetScale(), size, 22);
    };
    switch (move)
    {
    case Move::Throw:
    {
        const float x = feetX + dir*(raised ? -37 : 39)*GetScale();
        const float y = feetY - (raised ? 67 : 42)*GetScale();
        DrawCue(renderer, Cue::Ember, x, y, 32, 32);
        DrawCue(renderer, Cue::Glint, x, y, 34, 16);
        break;
    }
    case Move::Sweep:
        if (kind == 'D')
        {
            spark(raised ? -60.f : 67.f, raised ? 96.f : 18.f, 34);
            DrawCue(renderer, Cue::Brush, feetX+dir*45, feetY-32, 74, 38, 0, facingLeft);
        }
        else
        {
            DrawCue(renderer, Cue::Brush, feetX+dir*78, feetY-48, 114, 62, 0, facingLeft);
            spark(raised ? 110.f : 108.f, raised ? 196.f : 18.f, 42);
        }
        break;
    case Move::Leap:
    case Move::Charge:
    {
        const float travel = std::min(880.0f*.48f, std::abs(warningTargetX-feetX));
        if (raised && move == Move::Leap)
            spark(54, 83, 92);
        else
            spark(68, 39, 92);
        if (move == Move::Charge)
            DrawCue(renderer, Cue::Direction, feetX+dir*travel*.5f, feetY-10, travel, 24, 0, facingLeft);
        else
            DrawCue(renderer, Cue::Pool, feetX+dir*(travel+21), feetY-3, 174, 34);
        break;
    }
    case Move::Swipe:
        spark(87, 59, 86);
        DrawCue(renderer, Cue::Claws, feetX+dir*98, feetY-43, 55, 64, dir*.5f, facingLeft);
        break;
    case Move::Slam:
        spark(raised ? 52.f : 68.f, raised ? 110.f : 39.f, 92);
        DrawCue(renderer, Cue::Direction, feetX+dir*162, feetY-24, 204, 40, 0, facingLeft);
        DrawCue(renderer, Cue::Ember, feetX+dir*60, feetY-24, 48, 48);
        break;
    case Move::Paint:
        DrawCue(renderer, Cue::Ember, feetX+dir*(raised ? 124 : 43), feetY-(raised ? 99 : 182), 52, 52);
        DrawCue(renderer, Cue::Direction, feetX+dir*142, feetY-68, 164, 20, 0, facingLeft);
        break;
    case Move::Warp:
    {
        const float dest = WarpDestination(warningTargetX);
        DrawCue(renderer, Cue::Pool, dest, feetY-3, 108, 24);
        DrawCue(renderer, Cue::Glint, dest, feetY-48, 22, 80);
        break;
    }
    case Move::Phase:
        DrawCue(renderer, Cue::Ember, feetX, feetY-92, 92, 92);
        DrawCue(renderer, Cue::Glint, feetX, feetY-92, 170, 46);
        break;
    }
}

void InkEnemy::Draw(SpriteRenderer& renderer) const
{
    Enemy::Draw(renderer);
    if (IsDead())
        return;
    if (GetState() == State::Windup)
        DrawWarning(renderer);
    if (shotActive)
    {
        const Texture& sheet = kind == 'T' ? resources.wave : kind == 'F' ? resources.stroke : resources.blob;
        const float w = kind == 'T' ? 120.0f : kind == 'F' ? 104.0f : 48.0f;
        const float h = kind == 'S' ? w : w * 0.5f;
        renderer.Draw(sheet, shotX - w / 2, shotY - h / 2, w, h, speedX > 0, Frame(std::fmod(shotTime, 0.24f) / 0.24f));
    }
    if (splash > 0)
        renderer.Draw(resources.splash, shotX - 44, shotY - 66, 88, 88, false, Frame(1 - splash / 0.24f));
}
