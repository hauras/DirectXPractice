#include "Game/Kunai/FoxKunai.h"
#include "Game/World/Level.h"
#include "Game/Effects/PlumBurst.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float SpreadAngle = .26179939f;
    constexpr float HopRange = 260.f;
    constexpr float HopDelay = .18f;
    constexpr int MaxHops = 3;
    constexpr int MoonDamage = 18;

    // 검기 선분과 적의 현재 몸 상자를 검사한다. 대각선의 빈 모서리에는 피해를 주지 않는다.
    bool Crosses(float x, float y, float endX, float endY, const Enemy& enemy)
    {
        float nearT = 0, farT = 1;
        auto clip = [&](float start, float delta, float low, float high)
        {
            if (std::abs(delta) < .0001f) return start >= low && start <= high;
            const float a = (low-start)/delta, b = (high-start)/delta;
            nearT = std::max(nearT, std::min(a,b));
            farT = std::min(farT, std::max(a,b));
            return nearT <= farT;
        };
        const float w = enemy.GetBodyHalfWidth()+10;
        return clip(x,endX-x,enemy.GetFeetX()-w,enemy.GetFeetX()+w) &&
               clip(y,endY-y,enemy.GetFeetY()-enemy.GetBodyHeight()-10,enemy.GetFeetY()+10);
    }
}

void FoxKunai::Retire(std::unique_ptr<Kunai> previous)
{
    if (previous && previous->IsAwakened() &&
        (previous->IsFlying() || previous->Kind() == KunaiKind::Explosive))
        shots.push_back(std::move(previous));
}

void FoxKunai::Spread(const Kunai& main, const KunaiResources& resources)
{
    if (!main.IsAwakened() || !main.IsFlying() || main.Kind()!=KunaiKind::Normal) return;
    for (float offset : {-SpreadAngle, SpreadAngle})
    {
        auto side = CreateKunai(KunaiKind::Normal, resources, true);
        const float angle = main.Angle()+offset;
        side->Throw(main.StartX(),main.StartY(),std::cos(angle),std::sin(angle));
        shots.push_back(std::move(side));
    }
}

void FoxKunai::ForgetEnemy(const Enemy* enemy)
{
    for (auto& shot : shots) shot->ForgetEnemy(enemy);
    for (auto& chain : chains)
        chain.visited.erase(std::remove(chain.visited.begin(),chain.visited.end(),enemy),chain.visited.end());
}

const Enemy* FoxKunai::Chain::Next(const EnemyList& enemies, const Level& level) const
{
    float best = HopRange;
    const Enemy* next = nullptr;
    for (const auto& e : enemies)
    {
        if (e->IsDead() || std::find(visited.begin(),visited.end(),e.get()) != visited.end()) continue;
        const float ex = e->GetFeetX(), ey = e->GetFeetY()-e->GetBodyHeight()*.5f;
        const float distance = std::hypot(ex-x,ey-y);
        if (distance < best && !level.IsPathBlocked(x,y,ex,ey))
        {
            next = e.get();
            best = distance;
        }
    }
    return next;
}

Combat::HitFeedback FoxKunai::Update(Kunai& main, float dt, const Level& level, EnemyList& enemies, PlumBurst& burst)
{
    Combat::HitFeedback result;
    for (auto& cut : cuts)
    {
        const bool pending = cut.time > 0;
        cut.time -= dt;
        if (!pending || cut.time > 0) continue;
        for (auto& e : enemies)
        {
            if (e->IsDead() || !Crosses(cut.x,cut.y,cut.endX,cut.endY,*e)) continue;
            const float x = e->GetFeetX(), y = e->GetFeetY()-e->GetBodyHeight()*.5f;
            if (level.IsPathBlocked(cut.x,cut.y,x,y)) continue;
            e->TakeDamage(MoonDamage,cut.x);
            burst.Spawn(x,y,1);
            result.hitStop = .035f;
            result.shake = .08f;
        }
    }
    cuts.erase(std::remove_if(cuts.begin(),cuts.end(),[](const Cut& c){return c.time <= -.13f;}),cuts.end());

    for (auto& chain : chains)
    {
        chain.time -= dt;
        if (chain.time > 0) continue;
        const Enemy* target = chain.Next(enemies,level);
        if (!target) { chain.hops = MaxHops; continue; }
        chain.visited.push_back(target);
        chain.x = target->GetFeetX();
        chain.y = target->GetFeetY()-target->GetBodyHeight()*.5f;
        result = Combat::Detonate(chain.x,chain.y,enemies,burst);
        ++chain.hops;
        chain.time += HopDelay;
    }
    chains.erase(std::remove_if(chains.begin(),chains.end(),[](const Chain& c){return c.hops>=MaxHops;}),chains.end());

    auto advance = [&](Kunai& shot)
    {
        const bool flying = shot.IsFlying();
        shot.Update(dt,level,enemies);
        if (!shot.IsAwakened()) return;
        if (shot.Kind()==KunaiKind::Piercing && flying && !shot.IsFlying())
        {
            const float ex = shot.IsStuck() ? shot.GetSurfaceX() : shot.GetX()+24*std::cos(shot.Angle());
            const float ey = shot.IsStuck() ? shot.GetSurfaceY() : shot.GetY()+24*std::sin(shot.Angle());
            cuts.push_back({shot.StartX(),shot.StartY(),ex,ey});
        }
        float x, y;
        const Enemy* attached = shot.ExplosionSource();
        if (shot.ConsumeExplosion(x,y))
        {
            result = Combat::Detonate(x,y,enemies,burst);
            Chain chain{x,y};
            if (attached) chain.visited.push_back(attached);
            chains.push_back(std::move(chain));
        }
    };
    advance(main);
    for (auto& shot : shots) advance(*shot);
    shots.erase(std::remove_if(shots.begin(),shots.end(),[](const auto& shot)
    {
        return !shot->IsFlying() && !(shot->Kind()==KunaiKind::Explosive && shot->IsActive());
    }),shots.end());
    return result;
}

void FoxKunai::Draw(SpriteRenderer& r, const Texture& white, const KunaiResources& resources,
                    const EnemyList& enemies, const Level& level) const
{
    for (const auto& shot : shots) shot->Draw(r);
    r.SetAdditive(true);
    for (const auto& cut : cuts)
    {
        const float dx = cut.endX-cut.x, dy = cut.endY-cut.y;
        const float length = std::hypot(dx,dy), angle = std::atan2(dy,dx);
        const float x = (cut.x+cut.endX-length)*.5f, y = (cut.y+cut.endY)*.5f;
        const bool flash = cut.time <= 0;
        const float alpha = flash ? 1+cut.time/.13f : .35f+.45f*(1-cut.time/.6f);
        const float width = flash ? 22.f : 6.f;
        r.Draw(white,x,y-width*.5f,length,width,false,{},angle,{.47f,.24f,1,1,alpha*.6f});
        r.Draw(white,x,y-width*.12f,length,width*.24f,false,{},angle,{.85f,.76f,1,1,alpha});
    }
    for (const auto& chain : chains)
    {
        if (const auto* next = chain.Next(enemies,level))
        {
            const float t = 1-chain.time/HopDelay;
            const float dx = next->GetFeetX()-chain.x;
            const float dy = next->GetFeetY()-next->GetBodyHeight()*.5f-chain.y;
            const float x = chain.x+dx*t, y = chain.y+dy*t;
            const float angle = std::atan2(dy,dx);
            const float length = std::min(100.f,std::hypot(dx,dy)*t);
            r.Draw(resources.pierceTrail,x-length*.5f*(1+std::cos(angle)),y-8-length*.5f*std::sin(angle),
                   length,16,false,{},angle,{1,.18f,.55f,.85f,.9f});
            r.Draw(resources.pierceImpact,x-15,y-15,30,30,false,{.25f,0,.25f,1},angle,{1,.38f,.65f,.6f,1});
        }
        const float size = 42+36*chain.time/HopDelay;
        r.Draw(resources.pierceImpact,chain.x-size*.5f,chain.y-size*.5f,size,size,false,
               {.25f,0,.25f,1},chain.time*9,{1,.18f,.52f,.85f,.9f});
    }
    r.SetAdditive(false);
}
