#include "Game/Enemies/Boss/InkPainter.h"
#include "Game/Enemies/Crow.h"
#include "Graphics/SpriteRenderer.h"
#include <cmath>

void InkPainter::DrawSequence(SpriteRenderer& renderer, float time) const
{
    const float spread = std::min(1.f,time/1.8f);
    for (int i=0;i<3;++i)
    {
        const float width = (320.f-62.f*i)*spread;
        renderer.Draw(resources.stroke,feetX-width*.5f,feetY-23+i*3.f,width,35.f,
                      i==1,Frame(time/3.6f),0,{.6f,.4f,.9f,0,.87f});
    }
    if (time < 2.15f)
        Pose(renderer, resources.inkstone, time / 1.95f, feetX, 0.63f, false, (2.15f - time) / 0.5f);
    if (time >= 1.65f)
        Pose(renderer, resources.appear, (time - 1.65f) / 1.8f, feetX, GetScale(), false, (time - 1.65f) / 0.35f);
}

namespace
{
    constexpr float BrandRadius = 78.f;
    constexpr float SweepReach = 228.f;
    constexpr float FloodTime = 6.f;
    constexpr float CutHeight = 74.f;
    constexpr float StoneRecovery = 2.1f;
}

void InkPainter::BeginPattern(float x)
{
    facingLeft = x < feetX;
    target = x;
    ChangeState(State::Windup);
    switch (action)
    {
    case Move::Phase:
        warning = 1.15f; duration = .2f; recovery = .16f;
        stoneHits = 0;
        summon = broken = revealed = false;
        PlaySound(resources.guardBreakSound,.85f);
        break;
    case Move::Scrolls:
        warning = .86f; duration = .28f; recovery = .32f;
        stoneHits = 0;
        break;
    case Move::MirrorSweep:
        // 뒤쪽 분신과 본체가 목표 방향으로 동시에 휘두른다.
        feetX = std::max(97.f,std::min(level->GetWidth()-97.f,x+(facingLeft ? 178.f : -178.f)));
        mirror = std::max(97.f,std::min(level->GetWidth()-97.f,x+(facingLeft ? -178.f : 178.f)));
        facingLeft = x<feetX;
        warning = .74f; duration = .21f; recovery = .46f;
        break;
    case Move::Brand:
        warning = PhaseNumber()==3 ? .49f : .64f; duration = .18f; recovery = .32f;
        break;
    case Move::Flood:
        warning = 1.f; duration = FloodTime; recovery = .42f;
        stoneHits = 0;
        revealed = false;
        break;
    case Move::CrossCut:
        warning = beat ? .55f : .78f; duration = .14f; recovery = .4f;
        break;
    default: break;
    }
}

float InkPainter::InkTop() const
{
    return feetY-318.f*std::min(1.f,GetStateTime()/4.7f);
}

void InkPainter::UpdateBehavior(float dt, float x, float y)
{
    if (PhaseDue() && (PhaseNumber()==1 || action!=Move::Phase))
    {
        ClearShot();
        action = NextMove();
        beat = 0;
        BeginPattern(x);
        return;
    }
    if (PhaseNumber()==1)
    {
        InkEnemy::UpdateBehavior(dt,x,y);
        return;
    }
    const float t = GetStateTime();
    if (GetState()==State::Windup && t>=warning)
    {
        ChangeState(State::Strike);
        PlaySound(resources.guardBreakSound,.54f);
        switch (action)
        {
        case Move::Scrolls: summon = true; break;
        case Move::MirrorSweep:
        {
            // 두 상자를 합치면 그 사이의 빈 공간도 맞으므로 플레이어와 겹치는 쪽만 전달한다.
            for (float origin : {feetX,mirror})
            {
                const bool left = target<origin;
                const float l = origin-(left ? SweepReach : 12.f);
                const float r = origin+(left ? 12.f : SweepReach);
                if (x>=l-11 && x<=r+11) SetAttackBox({l,feetY-99,r,feetY,15.f});
            }
            break;
        }
        case Move::Brand: SetAttackBox({target-BrandRadius,0,target+BrandRadius,feetY}); break;
        case Move::CrossCut:
            if (beat==1) SetAttackBox({target-54,0,target+54,feetY,15.f});
            else SetAttackBox({0,feetY-CutHeight,level->GetWidth(),feetY,15.f});
            break;
        default: break;
        }
    }
    else if (GetState()==State::Strike)
    {
        if (action==Move::Flood && y>InkTop())
            SetAttackBox({0,InkTop(),level->GetWidth(),feetY});
        if (t<duration) return;
        if ((action==Move::Brand || action==Move::CrossCut) && beat<2)
        {
            ++beat;
            BeginPattern(x);
        }
        else ChangeState(State::Recover);
    }
    else if (GetState()==State::Recover && t>=recovery)
    {
        broken = false;
        action = NextMove();
        beat = 0;
        BeginPattern(x);
    }
}

void InkPainter::SyncArena(Level& arena, EnemyList& enemies, float playerY)
{
    arena.seals.clear();
    if (PhaseNumber()==3 || IsDead())
    {
        for (auto& e : enemies)
            if (auto* crow = dynamic_cast<Crow*>(e.get())) crow->Dismiss();
    }
    if (IsDead() || broken || action==Move::Phase) return;
    const float mid = arena.GetWidth()*.5f;
    if (PhaseNumber()==2)
    {
        if (stoneHits >= 2) return; // 다음 족자 소환 때 벼루가 복구된다.
        stoneX = mid;
        arena.seals.push_back({stoneX,feetY-238,true});
        if (summon)
        {
            summon = false;
            int count = 0;
            for (const auto& e : enemies)
                if (dynamic_cast<Crow*>(e.get()) && !e->IsDead()) ++count;
            for (;count<2;++count)
            {
                auto crow = std::make_unique<Crow>(resources);
                crow->SetLevel(&arena);
                crow->SetFeetPosition(mid+(count ? 376 : -376),feetY-276);
                enemies.push_back(std::move(crow));
            }
        }
    }
    // 범람 예고 중에 벼루가 먼저 깨져 물이 아예 보이지 않는 경우를 막는다.
    if (Flooding() && GetState()==State::Strike)
    {
        arena.seals.push_back({mid-389,feetY-202,false});
        arena.seals.push_back({mid+389,feetY-202,false});
        arena.seals.push_back({mid,feetY-350,false});
        if (playerY<=feetY-200) revealed = true;
        stoneX = mid+223;
        if (revealed) arena.seals.push_back({stoneX,feetY-411,true});
    }
}

void InkPainter::BreakStone(Level& arena)
{
    if (IsDead() || broken) return;
    ++stoneHits;
    if (PhaseNumber()==2 && stoneHits<2) return;
    arena.seals.clear();
    broken = true;
    summon = false;
    ChangeState(State::Recover);
    recovery = StoneRecovery;
    PlaySound(resources.guardBreakSound,.96f);
}

int InkPainter::Hint() const
{
    if (IsDead() || PhaseNumber()==1 || action==Move::Phase) return -1;
    if (broken) return 4;
    if (PhaseNumber()==2) return stoneHits >= 2 ? -1 : (stoneHits ? 1 : 0);
    if (Flooding() && GetState()==State::Strike) return revealed ? 3 : 2;
    return -1;
}

bool InkPainter::DrawCustomBody(SpriteRenderer& r, const SpriteTint& tint) const
{
    if (PhaseNumber()==1) return false;
    const bool wind = GetState()==State::Windup;
    const bool recovering = GetState()==State::Recover;
    const float t = GetStateTime();
    const float progress = wind ? std::min(1.f,t/warning) : 1;
    int pose = 0;
    if (broken) pose = PhaseNumber()==3 ? 15 : 1;
    else if (PhaseNumber()==3)
    {
        if (action==Move::Phase) pose = 8+std::min(3,int(progress*4));
        else if (action==Move::Flood) pose = recovering ? 15 : progress<.6f ? 12 : wind ? 13 : 14;
        else pose = recovering ? 10 : wind ? (progress<.5f ? 11 : 12) : 13;
    }
    else if (action==Move::MirrorSweep)
        pose = recovering ? 7 : wind ? (progress<.5f ? 4 : 5) : 6;
    else pose = recovering ? 0 : progress<.33f ? 1 : progress<.68f ? 2 : 3;

    auto draw = [&](float x,bool left,SpriteTint color)
    {
        // 두 번째 줄의 긴 붓 끝은 바로 앞 칸 여백까지 이어진다.
        const int trim = pose==6 ? 23 : 0;
        const float width = 313.5f+trim-(pose==5 ? 23 : 0);
        const float scale = .75f;
        const UvRect uv{(pose%4*313.5f-trim)/1254.f,pose/4*.25f,width/1254.f,.25f};
        const float pivot = left ? 157.f+trim : width-157.f-trim;
        r.Draw(resources.painterWrath,x-pivot*scale,feetY-(pose>=12 ? 282 : 286)*scale,
               width*scale,320*scale,!left,uv,0,color);
    };
    if (action==Move::MirrorSweep && !recovering)
        draw(mirror,target<mirror,{.65f,.34f,1,.46f,.76f});
    draw(feetX,facingLeft,tint);
    return true;
}

void InkPainter::Draw(SpriteRenderer& r) const
{
    if (IsDead() || PhaseNumber()==1)
    {
        InkEnemy::Draw(r);
        return;
    }
    Enemy::Draw(r);
    DrawSpell(r);
}

void InkPainter::DrawSpell(SpriteRenderer& r) const
{
    const float t = GetStateTime(), w = level->GetWidth();
    const bool wind = GetState()==State::Windup;
    const bool strike = GetState()==State::Strike;
    auto cue = [&](Cue kind,float x,float y,float width,float height,float angle=0.f,bool flip=false)
    {
        SpriteTint tint;
        tint.cue = kind;
        tint.progress = wind ? std::min(1.f,t/warning) : 1.f;
        r.Draw(resources.aimLine,x-width/2,y-height/2,width,height,flip,{},angle,tint);
    };
    auto rect = [&](float x,float y,float width,float height,SpriteTint tint)
    {
        r.Draw(resources.aimLine,x,y,width,height,false,{},0,tint);
    };
    auto stroke = [&](float x,float y,float width,float height,bool vertical)
    {
        rect(x,y,width,height,{.10f,.02f,.17f,1,strike ? .91f : .40f});
        const float cx=x+width*.5f, cy=y+height*.5f;
        if (wind)
            cue(Cue::Direction,cx,cy,vertical ? height : width,40,vertical ? 1.57f : 0);
        if (strike)
            for (float d=0;d<(vertical ? height : width);d+=103)
                r.Draw(resources.stroke,(vertical ? cx : x+d)-74,(vertical ? y+d : cy)-48,148,96,
                       false,Frame(t/duration),vertical ? 1.57f : 0);
    };
    if (broken)
    {
        if (t<.48f)
            r.Draw(resources.inkstone,stoneX-85,feetY-(PhaseNumber()==2 ? 323 : 496),170,170,false,
                   {t<.28f ? .5f : .75f,0,.25f,1});
        return;
    }
    if (PhaseNumber()==2 && (action!=Move::Phase || t>.35f))
    {
        // 소환 시트에서 족자를 잘라 전장 위에 걸어 둔다.
        const float columns[] = {.18f,.5f,.82f};
        for (int i=0;i<3;++i)
        {
            const float x = w*columns[i], y = 118+7*std::sin(t*3+i);
            r.Draw(resources.painterWrath,x-41,y,82,185,false,
                   {21.f/1254,107.f/1254,42.f/1254,96.f/1254},0,{.64f,.36f,.94f,.25f,.84f});
            if (action==Move::Scrolls && wind) cue(Cue::Ember,x,y+116,100,100);
        }
    }
    if (action==Move::Phase)
    {
        if (wind) cue(Cue::Pool,feetX,feetY-4,300,54);
        return;
    }
    if (action==Move::Flood && strike)
    {
        const float top = InkTop();
        rect(0,top,w,feetY-top+26,{.032f,.008f,.07f,1,.9f});
        for (float x=0;x<w;x+=32)
        {
            const float ripple = 4*std::sin(x*.032f+t*5);
            rect(x,top+ripple,32,4,{.89f,.18f,.55f,1,.92f});
            rect(x,top+ripple+5,32,8,{.34f,.11f,.52f,1,.8f});
            if (int(x)%128==0)
                r.Draw(resources.splash,x-42,top-58,84,78,false,Frame(std::fmod(t*2+x*.01f,1.f)));
        }
    }
    if (wind || strike)
    {
        if (action==Move::MirrorSweep)
            for (float origin : {feetX,mirror})
            {
                const bool left = target<origin;
                const float cx = origin+(left ? -1 : 1)*SweepReach*.5f;
                if (wind) cue(Cue::Direction,cx,feetY-53,SweepReach,58,0,left);
                else r.Draw(resources.stroke,cx-124,feetY-111,248,117,!left,Frame(t/duration));
            }
        if (action==Move::Brand || (action==Move::CrossCut && beat==1))
        {
            const float radius = action==Move::Brand ? BrandRadius : 54;
            stroke(target-radius,0,radius*2,feetY,true);
            if (wind) cue(Cue::Pool,target,feetY-6,radius*2,28);
        }
        if (action==Move::CrossCut && beat!=1)
            stroke(0,feetY-CutHeight,w,CutHeight,false);
    }
    for (const auto& seal : level->seals)
    {
        if (seal.stone)
        {
            r.Draw(resources.ringTexture,seal.x-53,seal.y-53,106,106,false,{},t,{1,.32f,.46f,.86f,.9f});
            r.Draw(resources.inkstone,seal.x-78,seal.y-79,156,156,false,{stoneHits*.25f,0,.25f,1});
        }
        else
        {
            rect(seal.x-62,seal.y,124,10,{.4f,.14f,.45f,1,1});
            rect(seal.x-62,seal.y,124,3,{1,.69f,.94f,1,1});
            r.Draw(resources.ringTexture,seal.x-36,seal.y-36,72,72,false,{},-t);
            r.Draw(resources.markTexture,seal.x-30,seal.y-30,60,60,false,{0,0,1.f/3,1});
        }
    }
}
