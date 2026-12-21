#include "Game/Cinematics/AwakeningPrelude.h"
#include "Game/Awakening.h"
#include "Game/Characters/Player.h"
#include "Game/World/Camera2D.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <cmath>
#include "Core/Paths.h"

namespace
{
    constexpr float Hit = .32f, Land = 1.04f, Speak = 1.56f, Light = 3.72f, End = 5.95f;
    constexpr float Blast = .5f;
    float Unit(float t) { return std::max(0.f,std::min(1.f,t)); }
    float Ease(float t) { t = Unit(t); return t*t*(3-2*t); }

    // 한 손은 지면을 짚고, 가슴 쪽 손의 손가락이 구슬을 감싼다.
    void DrawGrip(SpriteRenderer& r, const Texture& white, float x, float y, float dir, float close)
    {
        const float unit = CharacterBase::Scale;
        auto pixel = [&](float dx,float dy,float w,float h,SpriteTint color)
        {
            r.Draw(white,x+(dir*dx-w*.5f)*unit,y+dy*unit,w*unit,h*unit,false,{},0,color);
        };
        const SpriteTint plum{.23f,.10f,.25f,1,1}, skin{1,.79f,.74f,1,1};
        pixel(-1,-5,7,10,plum);
        pixel(-1,-4,9,7,plum);
        pixel(-1,-4,6,8,{.96f,.27f,.67f,1,1});
        pixel(-1,-2,8,4,{1,.46f,.82f,1,1});
        pixel(0,-3,3,3,{1,1,.92f,1,1});
        for (int i=0;i<4;++i)
        {
            const float reach = Ease(close*1.6f-.18f*i);
            const float fx = -7.f+reach*5.f+(i==1 ? 1 : 0);
            const float fy = -3.f+2*i+(1-reach)*3;
            pixel(fx,fy,6,2,plum);
            pixel(fx+.5f,fy,5,1.35f,skin);
        }
        pixel(-6+close*5,-6+3*close,5,3,skin);
    }
}

bool AwakeningPrelude::Prepare(ID3D11Device* device, Audio& sound)
{
    audio = &sound;
    heartbeat = sound.Load(L"fox_heartbeat.wav");
    if (!petal.Load(device,GetExecutableDirectory()+L"assets\\sprites\\petal.png")) return false;
    impact = sound.Load(L"hit_heavy.wav");
    hurt = sound.Load(L"player_hurt.wav");
    bell = sound.Load(L"foxfire_bell.wav");
    voice = sound.Load(L"dialogue_string.wav");
    BYTE pixels[64*64*4];
    for (int i=0;i<64*64;++i)
    {
        const float d = Unit(1-std::hypot(i%64-31.5f,i/64-31.5f)/32.f);
        pixels[i*4] = pixels[i*4+1] = pixels[i*4+2] = 255;
        pixels[i*4+3] = static_cast<BYTE>(255*d*d);
    }
    return glow.LoadRGBA(device,64,64,pixels) &&
           thought.Prepare(device,L"이대로는…… 저 녀석이 마을까지 내려가겠어.") &&
           mother.Prepare(device,L"……어머니?") &&
           skipHint.Prepare(device,L"Space   건너뛰기");
}

void AwakeningPrelude::Begin(Player& player, const Enemy& tiger, const Level& level, bool repeat)
{
    repeated = repeat;
    previousRise = 0;
    time = 0;
    thought.Restart();
    mother.Restart();
    startX = player.GetFeetX();
    startY = player.GetFeetY();
    tigerX = tiger.GetFeetX();
    tigerY = tiger.GetFeetY();
    direction = startX < tigerX ? -1.f : 1.f;
    // 호랑이의 뜰은 양쪽 출입구와 같은 높이의 평지다.
    const auto* door = level.FindDoor("west");
    floorY = door ? door->arriveY : level.GetStartY();
    landingX = std::max(39.f,std::min(level.GetWidth()-39.f,startX+direction*255.f));
    // 벽에 몰리면 포효의 반동으로 호랑이 쪽도 물러난다.
    tigerEnd = tigerX-direction*std::max(0.f,205.f-direction*(landingX-tigerX));
    pushX = tigerEnd;
    const float room = direction>0 ? tigerEnd-85 : level.GetWidth()-85-tigerEnd;
    pushEnd = tigerEnd-direction*std::max(0.f,std::min(room,135.f));
    player.BeginRecoil(tigerX);
}

bool AwakeningPrelude::Update(float dt, bool skip, Player& player, EnemyList& enemies, Camera2D& camera)
{
    const float old = time;
    time = skip ? End : time+dt*(repeated ? 1.9f : 1.f);
    const float u = Unit((time-Hit)/(Land-Hit));
    const float slide = Unit((time-Land)/.24f);
    const float distance = landingX-startX;
    const float x = startX+distance*(.88f*(2*u-u*u)+.12f*slide*(2-slide));
    player.SetFeetPosition(x,startY+(floorY-startY)*u*u-4*84*u*(1-u));
    for (auto& enemy : enemies)
        if (enemy->IsBoss())
            enemy->SetFeetPosition(tigerX+(tigerEnd-tigerX)*Ease(u),tigerY+(floorY-tigerY)*u);
    if (time >= (repeated ? Land+.24f : End))
    {
        player.SetFeetPosition(landingX,floorY);
        Reset();
        return true;
    }
    camera.UpdateShake(dt);
    if (old<Hit && time>=Hit)
    {
        camera.Shake(.2f);
        audio->Play(impact,.9f,.72f);
    }
    if (old<Land && time>=Land)
    {
        camera.Shake(.1f);
        audio->Play(hurt,.6f,.9f);
    }
    if (time>=Speak) thought.UpdateWithSound(dt,*audio,voice);
    if (time>=Light+.44f) mother.UpdateWithSound(dt,*audio,voice);
    if (old<Light && time>=Light) audio->Play(bell,.72f,1.17f);
    return false;
}

void AwakeningPrelude::AdvanceRise(float dt, float progress, bool skip, EnemyList& enemies, Camera2D& camera)
{
    if (!skip)
    {
        for (float beat : {.07f,.29f})
            if (previousRise<beat && progress>=beat)
                audio->Play(heartbeat,beat<.2f ? .8f : 1.f,1,0);
        if (previousRise<Blast && progress>=Blast)
        {
            camera.Shake(.17f);
            audio->Play(impact,.78f,.81f,0);
            audio->Play(bell,.72f,1.18f,0);
        }
    }
    camera.UpdateShake(dt);
    previousRise = progress;
    pushX = tigerEnd+(pushEnd-tigerEnd)*Ease((progress-Blast-.055f)/.23f);
    for (auto& enemy : enemies)
        if (enemy->IsBoss()) enemy->SetFeetPosition(pushX,floorY);
}

void AwakeningPrelude::Draw(SpriteRenderer& r, const Texture& white, const EnemyResources& assets,
                            const Player& p, const Level& level, const Camera2D& camera,
                            const Awakening& awakening, float w, float h) const
{
    const bool rising = awakening.Rising();
    const float rise = awakening.RiseProgress();
    const float clock = rising ? End : time;
    const float focus = Ease((clock-Land)/2.f)*(1-Ease((rise-.19f)/.58f));
    const float zoom = 1+1.62f*focus;
    const float x = p.GetFeetX(), y = p.GetFeetY();
    camera.Apply(r);
    if (focus>0)
    {
        const float dx = std::max(0.f,std::min(w-w/zoom,x-w*.5f/zoom));
        const float dy = std::max(0.f,std::min(h-h/zoom,y-56.f-h*.5f/zoom));
        r.SetCameraOffset(-dx+(1-1/zoom)*w*.5f+camera.ShakeX()/zoom,-dy+(1-1/zoom)*h*.62f+camera.ShakeY()/zoom);
    }
    r.SetZoom(zoom);
    level.Draw(r,camera.X(),camera.Y(),w,h);
    const float u = Unit((clock-Hit)/(Land-Hit));
    const float bx = rising ? pushX : tigerX+(tigerEnd-tigerX)*Ease(u), by = tigerY+(floorY-tigerY)*u;
    const float cell = float(assets.roar.GetHeight()), scale = CharacterBase::Scale*1.8f;
    const float size = cell*scale;
    r.SetSmooth(true);
    r.Draw(assets.roar,bx-size*.5f,by-(cell-16)*scale,size,size,direction>0,
           {std::min(3,int(clock*6))*.25f,0,.25f,1});
    r.SetSmooth(false);
    r.Draw(white,0,0,level.GetWidth(),level.GetHeight(),false,{},0,{.035f,.01f,.09f,1,.52f*focus});
    if (time>=Hit && u<1)
    {
        const float radius = 55+u*430;
        r.Draw(assets.ringTexture,bx-radius,by-75-radius,2*radius,2*radius,false,{},0,
               {.85f,.48f,1,1,.9f*(1-u)});
    }
    if (rising) awakening.DrawTails(r,white,p);
    const float grip = Ease((clock-Light-.28f)/.92f);
    const float lift = Ease((rise-.04f)/.29f);
    const float breath = -1.55f*std::pow(std::sin((clock-Land-.32f)*2.65f),2.f)*(1-grip)-1.2f*lift;
    const float bow = .11f*grip-.30f*lift;
    if (clock<Hit) p.Draw(r);
    else p.DrawRecoil(r,u,clock-Land,rise,breath,bow);
    const float cx = x-direction*10, cy = y-32+breath;
    if (clock>=Land+.32f && rise<.34f)
        DrawGrip(r,white,cx,cy,-direction,grip);
    if (clock>=Light)
    {
        const float t = clock-Light;
        const float power = rising ? (.35f+.65f*Ease((rise-.32f)/.14f))*(1-Ease((rise-.45f)/.32f)) : Ease(t/.3f);
        const float radius = rising ? 52+78*Ease(rise*2) : 16+5*std::sin(10*t)+80*Ease((t-1.03f)/1.18f);
        const float glowY = cy-18*Ease((rise-.34f)/.32f);
        r.SetAdditive(true);
        r.Draw(glow,cx-radius,glowY-radius,2*radius,2*radius,false,{},0,{1,.26f,.75f,1,power});
        if (rise<.34f)
            r.Draw(glow,cx-8,cy-8,16,16,false,{},0,{1,1,1,1,power*.75f});
        r.SetAdditive(false);
    }
    if (rising && rise>.16f && rise<.34f)
    {
        // Eye at (126,121) relative to the same neck pivot as the hair.
        const float ex = x-direction*(15+15*std::cos(bow)-4*std::sin(bow))*CharacterBase::Scale;
        const float ey = y+(15*std::sin(bow)+4*std::cos(bow)-59)*CharacterBase::Scale+breath;
        const float pulse = std::sin((rise-.16f)*3.141593f/.18f);
        r.SetAdditive(true);
        r.Draw(glow,ex-12,ey-9,24,18,false,{},0,{1,.06f,.28f,1,pulse});
        r.Draw(glow,ex-25*pulse,ey-1.6f,50*pulse,3.2f,false,{},0,{1,.7f,.92f,1,pulse});
        r.Draw(white,ex-1.5f,ey-.7f,3,1.4f,false,{},0,{1,1,1,1,pulse});
        r.SetAdditive(false);
    }
    if (rise>Blast)
    {
        const float t = (rise-Blast)/(1-Blast);
        const float wave = Unit(t*2.8f);
        const float radius = 42+495*wave;
        r.SetAdditive(true);
        r.Draw(assets.ringTexture,x-radius,y-45-radius,2*radius,2*radius,false,{},0,
               {1,.55f,.86f,1,1-wave});
        r.SetAdditive(false);
        for (int i=0;i<48;++i)
        {
            const float angle = i*2.4f;
            const float reach = (140+float(i*71%350))*t*(2-t);
            const float px = x+std::cos(angle)*reach;
            const float py = y-38-std::abs(std::sin(angle))*reach*.65f+76*t*t;
            const float size = 9.f+i%8;
            if (py<floorY)
                r.Draw(petal,px-size*.5f,py-size*.5f,size,size,false,{i%4*.25f,0,.25f,1},
                       angle+8*t,{1,1,1,1,1-Ease((t-.55f)/.45f)});
        }
    }
    r.SetZoom(1);
    r.SetCameraOffset(0,0);
    const SpriteTint black{.025f,.01f,.06f,1,.92f*(1-Ease((rise-.6f)/.4f))};
    r.Draw(white,0,0,w,h*.085f,false,{},0,black);
    r.Draw(white,0,h*.85f,w,h*.15f,false,{},0,black);
    const float s = h/720.f;
    skipHint.Draw(r,w-(skipHint.Width()*.55f+24)*s,16*s,.55f*s,512,.8f*black.opacity);
    if (rising)
    {
        r.Draw(white,0,0,w,h,false,{},0,{.055f,.012f,.1f,1,1-Ease(rise*6)});
        return;
    }
    thought.DrawLines(r,w*.5f,h*.896f,.94f*s,Unit((Light+.2f-time)*3),true);
    mother.DrawLines(r,w*.5f,h*.896f,.94f*s,Unit((End-.32f-time)*3),true);
    const float flash = time>=Hit ? .65f*Unit(1-(time-Hit)*6) : 0.f;
    r.Draw(white,0,0,w,h,false,{},0,{1,.86f,1,1,std::max(flash,Ease((time-End+.48f)/.48f))});
}
