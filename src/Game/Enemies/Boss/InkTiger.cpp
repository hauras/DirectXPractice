#include "Game/Enemies/Boss/InkTiger.h"
#include "Graphics/SpriteRenderer.h"
#include <cmath>

void InkTiger::DrawSequence(SpriteRenderer& renderer, float time) const
{
    const float brush = feetX + 140;
    if (time < 1.75f)
        Pose(renderer, resources.summon, time / 1.45f, brush, 1.15f, true, 1);
    else if (time < 2.45f)
        Pose(renderer, resources.disciple.dissolve, (time - 1.75f) / 0.7f, brush + 39, 1.15f, false, 1);
    if (time >= 1.08f && time < 2.48f)
        Pose(renderer, resources.tigerRise, (time - 1.08f) / 1.4f, feetX, GetScale(), false, 1);
    if (time >= 2.48f)
        Pose(renderer, resources.roar, (time - 2.48f) / 1.12f, feetX, GetScale(), false, 1);
}



namespace
{
    constexpr float AmbushRadius = 93.f;
    constexpr float SpikeStep = 216.f;
    constexpr float SpikeRadius = 38.f;
    constexpr float TrailDelay = .34f;
    constexpr float WaveRadius = 36.f;
    constexpr float RushHalfWidth = 62.f;
}

float InkTiger::Edge(float x) const
{
    return std::max(100.f,std::min(x,level->GetWidth()-100.f));
}

bool InkTiger::PushesPlayer() const
{
    // 돌진이 플레이어를 판정 밖으로 밀거나 벽에 가두지 않도록 한다.
    return !furious || (action != Move::MoonHunt && action != Move::Ambush);
}

void InkTiger::PrepareBeat(float targetX)
{
    from = feetX;
    facingLeft = targetX < feetX;
    connected = false;
    ChangeState(State::Windup);
    switch (action)
    {
    case Move::Phase:
        warning = .56f; duration = .32f; rest = .14f;
        PlaySound(resources.guardBreakSound,.85f);
        break;
    case Move::Ambush:
        destination = Edge(targetX);
        warning = .72f; duration = .26f; rest = .16f;
        break;
    case Move::TripleClaw:
        warning = beat == 0 ? .42f : beat == 1 ? .21f : .56f;
        duration = .13f; rest = .34f;
        break;
    case Move::MoonHunt:
        // 벽 바로 앞에서 짧게 제자리 돌진하지 않는다.
        if (beat > 0 || std::abs(Edge(facingLeft ? 0 : level->GetWidth())-feetX) < 260)
            facingLeft = feetX > level->GetWidth()*.5f;
        destination = Edge(facingLeft ? 0 : level->GetWidth());
        warning = beat == 0 ? .76f : .64f;
        duration = std::max(.19f,std::abs(destination-from)/(beat == 2 ? 2100.f : 1740.f));
        rest = Exhaustion;
        break;
    case Move::Quake:
        warning = .68f;
        duration = std::max(feetX,level->GetWidth()-feetX)/ShotSpeed();
        rest = .18f;
        break;
    case Move::SpikeRain:
        destination = targetX;
        warning = beat == 0 ? .78f : .56f;
        duration = .17f; rest = .36f;
        break;
    default: break;
    }
}

void InkTiger::StartStrike()
{
    ChangeState(State::Strike);
    PlaySound(resources.guardBreakSound, action == Move::TripleClaw ? .38f : .64f);
    switch (action)
    {
    case Move::Ambush:
        feetX = destination;
        SetAttackBox({feetX-AmbushRadius,feetY-165,feetX+AmbushRadius,feetY});
        break;
    case Move::TripleClaw:
    {
        const float reach = beat == 2 ? 212.f : 158.f;
        SetAttackBox({feetX-(facingLeft ? reach : 30),feetY-(beat == 2 ? 120 : 92),
                      feetX+(facingLeft ? 30 : reach),feetY,beat == 2 ? 15.f : 10.f});
        break;
    }
    default: break;
    }
}

void InkTiger::UpdateStrike(float dt, float x, float y)
{
    const float t = GetStateTime();
    if (action == Move::MoonHunt)
    {
        const float old = feetX;
        MoveBy(from+(destination-from)*std::min(1.f,t/duration)-feetX,0);
        // 지난 위치부터 이번 위치까지 검사한다. 한 돌진에 회피 판정도 한 번만 준다.
        const float l = std::min(old,feetX)-RushHalfWidth, r = std::max(old,feetX)+RushHalfWidth;
        if (!connected && x >= l-10 && x <= r+10 && y >= feetY-85)
        {
            SetAttackBox({l,feetY-85,r,feetY,20.f});
            connected = true;
        }
    }
    if (action == Move::Quake && !connected)
    {
        const float dir = x < feetX ? -1.f : 1.f;
        const float a = feetX + dir*ShotSpeed()*std::max(0.f,t-dt);
        const float b = feetX + dir*ShotSpeed()*t;
        const float l = std::min(a,b)-WaveRadius, r = std::max(a,b)+WaveRadius;
        if (x >= l-10 && x <= r+10 && y >= feetY-44)
        {
            SetAttackBox({l,feetY-44,r,feetY,15.f});
            connected = true;
        }
    }
    if (t < duration) return;
    const bool repeated = action == Move::TripleClaw || action == Move::MoonHunt || action == Move::SpikeRain;
    if (repeated && beat < 2)
    {
        ++beat;
        PrepareBeat(x);
    }
    else
        ChangeState(State::Recover);
}

void InkTiger::OnAwakeningBlast(float playerX)
{
    if (IsDead()) return;
    // Advance the health floor now so the player can punish the stagger before the roar.
    if (PhaseDue()) action = NextMove();
    if (action != Move::Phase) return;
    furious = false;
    ClearShot();
    velocityY = 0;
    facingLeft = playerX < feetX;
    Stagger(1.f,0.f,playerX);
}

void InkTiger::UpdateBehavior(float dt, float x, float y)
{
    if (!furious && PhaseNumber()==2)
    {
        furious = true;
        PrepareBeat(x);
        return;
    }
    if (!furious)
    {
        if (!PhaseDue())
        {
            InkEnemy::UpdateBehavior(dt,x,y);
            return;
        }
        // 첫 각성 연출 중에는 월드가 정지한다. 돌아오면 기존 충격파를 지우고 착지 후 포효한다.
        ClearShot();
        if (!IsOnGround()) return;
        furious = true;
        action = NextMove();
        PrepareBeat(x);
        return;
    }
    const float t = GetStateTime();
    if (GetState() == State::Windup)
    {
        if (action == Move::MoonHunt && beat && t >= TrailDelay && t-dt < TrailDelay)
            SetAttackBox({std::min(trailStart,from),feetY-28,std::max(trailStart,from),feetY});
        if (t >= warning)
        {
            if (action == Move::MoonHunt) trailStart = from;
            StartStrike();
            if (action == Move::SpikeRain)
            {
                const float column = destination + std::round((x-destination)/SpikeStep)*SpikeStep;
                SetAttackBox({column-SpikeRadius,0,column+SpikeRadius,feetY,15.f});
            }
        }
    }
    else if (GetState() == State::Strike)
        UpdateStrike(dt,x,y);
    else if (t >= rest)
    {
        action = NextMove();
        beat = 0;
        PrepareBeat(x);
    }
}

bool InkTiger::DrawCustomBody(SpriteRenderer& r, const SpriteTint& tint) const
{
    if (!furious) return false;
    const bool winding = GetState()==State::Windup;
    const bool recovering = GetState()==State::Recover;
    const float t = GetStateTime();
    int pose = 8;
    switch (action)
    {
    case Move::Ambush: pose = winding ? (t < .23f ? 4 : 5) : recovering || t>.16f ? 7 : 6; break;
    case Move::TripleClaw: pose = winding ? 0 : beat+1; break;
    case Move::MoonHunt: pose = winding ? 9 : recovering ? 11 : 10; break;
    case Move::Quake: pose = winding ? 8 : 3; break;
    case Move::SpikeRain: pose = winding ? 8 : 0; break;
    default: pose = winding && t<.2f ? 9 : 8; break;
    }
    const UvRect uv{(pose%4)*.25f,(pose/4)/3.f,.25f,1.f/3};
    const float size = 192*GetScale();
    const float pivot = pose<4 ? .88f : pose<8 ? .85f : .835f;
    const float x = feetX-size*.5f, y = feetY-size*pivot;
    if (pose == 10)
        for (int i=3;i>0;--i)
            r.Draw(resources.tigerFury,x+(facingLeft ? 1 : -1)*i*33,y,size,size,!facingLeft,uv,0,
                   {1,.04f,.22f,.85f,.42f/i});
    r.Draw(resources.tigerFury,x,y,size,size,!facingLeft,uv,0,tint);
    return true;
}

void InkTiger::Draw(SpriteRenderer& r) const
{
    if (!furious || IsDead())
    {
        InkEnemy::Draw(r);
        return;
    }
    Enemy::Draw(r);
    DrawFury(r);
}

void InkTiger::DrawFury(SpriteRenderer& r) const
{
    const bool wind = GetState()==State::Windup;
    const bool hit = GetState()==State::Strike;
    const float t = GetStateTime();
    const float dir = facingLeft ? -1.f : 1.f;
    auto cue = [&](Cue kind,float x,float y,float w,float h,float progress,float angle=0.f,bool flip=false)
    {
        SpriteTint tint;
        tint.cue = kind;
        tint.progress = std::min(1.f,progress);
        r.Draw(resources.aimLine,x-w*.5f,y-h*.5f,w,h,flip,{},angle,tint);
    };
    auto pool = [&](float x,float w){ cue(Cue::Pool,x,feetY-4,w,30,t/warning); };
    switch (action)
    {
    case Move::Phase:
        if (wind)
        {
            const float size = 130+390*t/warning;
            r.Draw(resources.ringTexture,feetX-size*.5f,feetY-76-size*.5f,size,size,false,{},0,
                   {1,.08f,.18f,.9f,1-t/warning});
        }
        break;
    case Move::Ambush:
        if (wind)
        {
            pool(destination,AmbushRadius*2);
            cue(Cue::Direction,destination,feetY-76,150,45,t/warning,-1.57f);
        }
        else if (hit)
            cue(Cue::Claws,feetX,feetY-85,180,170,1);
        break;
    case Move::TripleClaw:
        if (wind || hit)
        {
            const float reach = beat==2 ? 212.f : 158.f;
            cue(Cue::Claws,feetX+dir*reach*.54f,feetY-54,reach,beat==2 ? 141.f : 104.f,
                wind ? t/warning : 1.f,dir*(beat==1 ? -.56f : .56f),facingLeft);
        }
        break;
    case Move::MoonHunt:
        if (wind)
        {
            cue(Cue::Direction,(from+destination)*.5f,feetY-58,std::abs(from-destination),54,t/warning,0,facingLeft);
            cue(Cue::Glint,feetX+dir*67,feetY-61,82,24,t/warning);
            if (beat && t<TrailDelay+.14f)
            {
                const float width = std::abs(from-trailStart);
                r.Draw(resources.aimLine,std::min(from,trailStart),feetY-28,width,28,false,{},0,
                       {1,.06f,.17f,1,t<TrailDelay ? .20f+.28f*t/TrailDelay : .85f});
                for (float x=std::min(from,trailStart)+34;x<std::max(from,trailStart);x+=76)
                    cue(Cue::Ember,x,feetY-12,54,44,t/TrailDelay);
            }
        }
        else if (!hit)
        {
            for (int i=0;i<3;++i)
            {
                const float a = 5*t+i*2.0944f;
                r.Draw(resources.ringTexture,feetX+43*std::cos(a)-9,feetY-126+10*std::sin(a),18,18,
                       false,{},0,{1,.78f,.26f,1,1});
            }
        }
        break;
    case Move::Quake:
        for (float side : {-1.f,1.f})
        {
            if (wind)
            {
                cue(Cue::Direction,feetX+side*166,feetY-21,292,42,t/warning,0,side<0);
                cue(Cue::Ember,feetX+side*57,feetY-24,52,48,t/warning);
            }
            if (hit) r.Draw(resources.wave,feetX+side*ShotSpeed()*t-60,feetY-57,120,60,side>0,
                            Frame(std::fmod(t,.24f)/.24f));
        }
        break;
    case Move::SpikeRain:
        for (float x=std::fmod(destination,SpikeStep)-SpikeStep;x<level->GetWidth()+SpikeRadius;x+=SpikeStep)
        {
            if (wind)
            {
                pool(x,SpikeRadius*2);
                cue(Cue::Direction,x,feetY*.5f,feetY,34,t/warning,1.57f);
                const float fall = std::max(0.f,(t/warning-.62f)/.38f);
                const float tip = 62+(feetY-62)*fall*fall;
                cue(Cue::Ember,x,tip,54,64,t/warning);
                r.Draw(resources.wave,x-62,tip-70,124,62,false,Frame(t/warning),1.5707963f);
            }
            else if (hit)
            {
                r.Draw(resources.aimLine,x-SpikeRadius,0,2*SpikeRadius,feetY,false,{},0,{.16f,.01f,.24f,1,.82f});
                cue(Cue::Claws,x,feetY*.5f,2*SpikeRadius,feetY,1);
                r.Draw(resources.splash,x-60,feetY-97,120,120,false,Frame(t/duration));
            }
        }
        break;
    default: break;
    }
}
