#include "Game/Awakening.h"
#include "Game/Characters/Player.h"
#include "Game/World/Level.h"
#include "Game/Effects/PlumBurst.h"
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"
#include <cmath>

namespace
{
    constexpr float Pi = 3.14159265f;
    constexpr float StrikeInterval = .085f;
    constexpr float Radius = 112.f;
}

bool Awakening::Initialize(ID3D11Device* device, Audio& output)
{
    audio = &output;
    chime = audio->Load(L"foxfire.wav");
    slash = audio->Load(L"hit_heavy.wav");
    return portrait.Load(device, GetExecutableDirectory() + L"assets\\sprites\\hero_awakened_concept.png") &&
        memory.Load(device, GetExecutableDirectory() + L"assets\\cutscenes\\awakening\\mother.png") &&
        lines[0].Prepare(device, L"「엄마, 구슬 안에 매화가 피었어!」") &&
        lines[1].Prepare(device, L"「그래. 엄마의 여우불을 반씩 나눠 담았단다.」") &&
        lines[2].Prepare(device, L"「무서울 땐 이 구슬을 꼭 쥐렴. 엄마 손처럼.」") &&
        skipHint.Prepare(device, L"Space   건너뛰기") &&
        title.Prepare(device, L"구미호 각성") &&
        vow.Prepare(device, L"어머니… 이 불꽃으로 봉인을 지킬게요.") &&
        hint.Prepare(device, L"검으로 맞혀 충전   ·   Q  각성   ·   다시 Q  매화 연속 베기") &&
        building.Prepare(device, L"여우불") && ready.Prepare(device, L"[ Q ]  구미호 각성") &&
        release.Prepare(device, L"[ Q ]  매화 연속 베기");
}

void Awakening::Reset(Player& player, bool learned, int charge)
{
    unlocked = learned;
    gauge = learned ? charge : 0;
    intro = remaining = elapsed = strikeTime = 0;
    strikes = 0;
    player.SetAwakened(false);
}

void Awakening::Charge(int amount)
{
    if (unlocked && !Active())
        gauge = std::min(100, gauge + amount);
}

void Awakening::Activate(Player& player, bool first, bool shortIntro)
{
    unlocked = true;
    gauge = 0;
    remaining = Duration;
    strikes = 0;
    intro = first ? (shortIntro ? RiseDuration : MemoryDuration + IntroDuration) : 0;
    elapsed = 0;
    player.SetAwakened(true);
    if (!first) audio->Play(chime,.86f,1,0);
}

void Awakening::AdvanceIntro(float dt, bool skip)
{
    const bool memoryPlaying = Remembering();
    intro = skip ? 0 : std::max(0.f, intro - dt);
    if (memoryPlaying && !Remembering())
        audio->Play(chime, .86f, 1, 0);
}

bool Awakening::Update(float dt, bool pressed, Player& player, EnemyList& enemies,
                       const Level& level, PlumBurst& burst)
{
    if (!Active())
    {
        if (pressed && gauge == 100)
            Activate(player, false);
        return false;
    }
    elapsed += dt;
    if (!strikes)
    {
        remaining = std::max(0.f, remaining - dt);
        if (remaining > 0 && !pressed)
            return false;

        // 발동 시점의 위치만 기억해 사라진 적을 참조하지 않는다.
        const float x = player.GetFeetX(), y = player.GetFeetY() - 36;
        centerX = x;
        centerY = y;
        float best = 280.f;
        for (const auto& enemy : enemies)
        {
            const float ex = enemy->GetFeetX(), ey = enemy->GetFeetY() - enemy->GetBodyHeight() * .5f;
            const float distance = std::hypot(ex-x, ey-y);
            if (!enemy->IsDead() && distance < best && !level.IsPathBlocked(x,y,ex,ey))
            {
                best = distance;
                centerX = ex;
                centerY = ey;
            }
        }
        remaining = strikeTime = 0;
    }
    strikeTime -= dt;
    while (strikeTime <= 0)
    {
        if (strikes == 5)
        {
            strikes = 0;
            player.SetAwakened(false);
            burst.Spawn(centerX, centerY, 3);
            return true;
        }
        ++strikes;
        strikeTime += StrikeInterval;
        audio->Play(slash, .34f, .95f + .1f * strikes);
        for (auto& enemy : enemies)
        {
            const float x = enemy->GetFeetX(), y = enemy->GetFeetY() - enemy->GetBodyHeight() * .5f;
            if (!enemy->IsDead() && std::hypot(x-centerX, y-centerY) <= Radius &&
                !level.IsPathBlocked(centerX,centerY,x,y))
                enemy->TakeDamage(strikes == 5 ? 12 : 7, centerX);
        }
    }
    return false;
}

void Awakening::DrawTails(SpriteRenderer& r, const Texture& white, const Player& player) const
{
    if (!Active()) return;
    const float progress = RiseProgress();
    const float unfurl = Rising() ? std::min(1.f,progress*1.6f) : 1.f;
    const float opacity = player.FoxTailOpacity()*unfurl;
    if (opacity <= 0) return;
    const float dir = player.IsFacingLeft() ? 1.f : -1.f;
    const float flare = player.TailFlare();
    const float spread = (player.IsRunning() ? .58f : 1.f + .45f*flare)*(.25f+.75f*unfurl);
    const float waist = Rising() ? 18.f+39.f*std::min(1.f,std::max(0.f,(progress-.24f)*2.3f)) : 57.f;
    for (int i = 8; i >= 0; --i)
    {
        const float phase = (Rising() ? (progress-1)*RiseDuration : elapsed) * 5 + i * .67f;
        const float tilt = (.204f * i - .27f) * spread + .065f * std::sin(phase);
        const float a = dir > 0 ? -tilt : Pi + tilt;
        const float length = (66 + 19*flare + 26 * std::sin(i * .45f) + 9 * std::cos(phase))*unfurl;
        SpriteTint tail;
        tail.cue = Cue::FoxTail;
        tail.progress = phase;
        tail.opacity = .95f * opacity;
        r.Draw(white, player.GetFeetX() + (std::cos(a)-1)*length*.5f,
               player.GetFeetY()-waist + std::sin(a)*length*.5f, length, 44, false, {}, a, tail);
    }
}

void Awakening::DrawStar(SpriteRenderer& r, const Texture& white) const
{
    for (int i = 0; i < strikes; ++i)
    {
        const float a = -Pi*.5f + i*Pi*.8f, b = a + Pi*.8f;
        const float x = centerX + Radius*(std::cos(a)+std::cos(b))*.5f;
        const float y = centerY + Radius*(std::sin(a)+std::sin(b))*.5f;
        const float angle = (a+b)*.5f + Pi*.5f;
        const float length = 2*Radius*std::sin(.4f*Pi);
        for (float width : {18.f, 7.f, 3.f})
            r.Draw(white,x-length*.5f,y-width*.5f,length,width,false,{},angle,
                   {1,width==3 ? .94f : .16f,.73f,1,width==18 ? .22f : .92f});
    }
}

void Awakening::DrawUI(SpriteRenderer& r, const Texture& white, float w, float h) const
{
    if (!unlocked) return;
    if (Remembering())
    {
        const float t = std::max(0.f, MemoryDuration + IntroDuration - intro);
        const int index = std::min(LineCount-1, int(t / LineDuration));
        const float local = t - index * LineDuration;
        const float alpha = std::min({1.f, t*3, (intro-IntroDuration)*3});
        const float light = std::max(0.f,1-t*3);
        r.Draw(white,0,0,w,h,false,{},0,{.055f+.945f*light,.012f+.848f*light,.1f+.9f*light,1,1});
        r.Draw(memory,0,0,w,h,false,{},0,{1,1,1,0,alpha});
        r.Draw(white,0,h*.79f,w,h*.21f,false,{},0,{.04f,.015f,.095f,1,.82f*alpha});
        const auto& text = lines[index];
        const float scale = std::min(h/900.f, w*.9f/text.Width());
        text.Draw(r,(w-text.Width()*scale)*.5f,h*.85f,scale,
                  static_cast<std::size_t>(local*14),alpha*std::min(1.f,(LineDuration-local)*4));
        const float hintScale = h/1450.f;
        skipHint.Draw(r,w*.98f-skipHint.Width()*hintScale,h*.94f,hintScale,512,.72f*alpha);
        return;
    }
    if (Presenting())
    {
        const float t = IntroDuration - intro;
        const float alpha = std::min({1.f,t*5,(intro-RiseDuration)*5});
        r.Draw(white,0,0,w,h,false,{},0,{.055f,.012f,.1f,1,1});
        const float height = std::min(h*.64f,w*.36f);
        const float width = height * portrait.GetWidth() / portrait.GetHeight();
        r.SetSmooth(true);
        r.Draw(portrait,(w-width)*.5f-80*(1-alpha)+8*t,h*.045f,width,height,false,{},0,{1,1,1,0,alpha});
        r.SetSmooth(false);
        auto line = [&](const TextRenderer& text, float y, float scale)
        {
            text.Draw(r,(w-text.Width()*scale)*.5f,h*y,scale,512,alpha);
        };
        line(title,.70f,1.1f);
        line(vow,.79f,.77f);
        line(hint,.89f,.61f);
        return;
    }
    const float ratio = Active() ? remaining/Duration : gauge*.01f;
    r.Draw(white,34,135,238,10,false,{},0,{.09f,.04f,.16f,1,.95f});
    if (ratio > 0)
        r.Draw(white,36,137,234*ratio,6,false,{},0,{1,.34f,.72f,1,1});
    if (!strikes)
        (Active() ? release : gauge == 100 ? ready : building).Draw(r,36,147,.56f,512,1);
}
