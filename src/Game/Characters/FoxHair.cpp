#include "Game/Characters/Player.h"
#include "Graphics/SpriteRenderer.h"
#include <cmath>
#include <vector>

namespace
{
    // 원본 칸을 100 x 100으로 환산한 머리 중심. 회전은 오른쪽을 보는 원본 기준.
    struct Head { float x, y, angle = 0; };
    constexpr Head idle[] = {{56,40},{56,40},{56,40},{56,41}};
    constexpr Head recovery[] = {{62,42,.12f},{65,57,.34f}};
    constexpr Head run[] = {{76,50},{76,50},{76,48},{76,48},{76,49},{74,49},{73,48},{75,48}};
    constexpr Head jump[] = {{68,54},{65,37},{64,36},{64,43},{65,30},{69,54}};
    constexpr Head spin[] = {{51,33},{69,48,.7f},{62,65,.35f},{39,36,-1.25f},{62,36},{54,34}};
    constexpr Head throwing[] = {{55,40},{55,40},{58,44},{58,44},{61,47},{56,40}};
    constexpr Head airThrowPoses[] = {{57,44},{59,44},{60,45},{58,45}};
    constexpr Head airSlash[] = {{62,47},{61,48},{55,47},{65,48}};
    constexpr Head combo[] = {{72,45},{58,46},{66,46},{67,44},{66,50},{60,41},
                              {60,37},{60,44},{66,51},{62,57},{57,41}};
    constexpr Head dash[] = {{59,48},{66,50},{63,51},{58,48}};
    constexpr Head cling[] = {{47,44},{47,41},{48,44},{49,50}};
    constexpr Head wall[] = {{39,48},{42,42},{35,45},{42,53}};
    constexpr Head hurt[] = {{51,42},{46,40},{53,45},{55,44}};
    constexpr Head hurtAir[] = {{49,37},{40,40},{56,43},{54,37}};
    // 순간이동 도중 몸이 빛으로 바뀐 칸은 비워 둔다.
    constexpr Head blinkOut[] = {{64,46},{65,45},{},{}};
    constexpr Head blinkIn[] = {{},{},{58,45},{58,51}};
    constexpr Head special[] = {{73,45},{70,41},{61,40},{63,46},
                                {69,28},{58,37,.9f},{64,48},{65,28},
                                {69,34},{57,35},{68,30},{59,26}};

    constexpr int Frames = 12, Width = 128, Height = 144;
    constexpr int RootX = 104, RootY = 44;
    struct Pixel { BYTE r,g,b,a; };
    constexpr Pixel outline{87,48,91,255}, shadow{161,110,166,255}, mid{211,171,213,255},
                    light{246,224,244,255}, shine{255,249,255,255}, rose{255,131,184,255};
}

bool Player::PrepareFoxHair(ID3D11Device* device)
{
    // 두 가지 흐름(늘어짐/질주), 몸 뒤와 앞 두 겹. 초기화 때만 도트 시트를 만든다.
    const int stride = Frames * Width;
    std::vector<Pixel> atlas(stride * Height * 4);
    for (int flow = 0; flow < 2; ++flow)
    for (int frame = 0; frame < Frames; ++frame)
    {
        const float phase = frame * 6.2831853f / Frames;
        auto put = [&](int layer, int x, int y, Pixel color)
        {
            x += RootX;
            y += RootY;
            if (x >= 0 && y >= 0 && x < Width && y < Height)
                atlas[((flow*2 + layer)*Height + y)*stride + frame*Width + x] = color;
        };
        for (int lock = 0; lock < 8; ++lock)
        {
            const int layer = lock >= 6;
            const int length = (flow ? 91 : 68) - (lock*13)%22;
            for (int d = 4; d < length; ++d)
            {
                const float t = float(d)/length;
                const float wave = std::sin(phase - 7*t + lock*.64f);
                const float lift = flow ? -5.f : 58.f;
                const float center = (layer ? -3.f : (lock-4)*2.f) + lift*t + (lock-4)*4*t +
                                     wave*(2+10*t) + 4*std::sin(9*t + lock*.58f);
                const float radius = (lock==7 ? 3.f : lock==6 ? 6.f : 9.f) * (1-t*t);
                for (int y = int(center-radius); y <= int(center+radius); ++y)
                {
                    const float f = (y-center)/std::max(1.f,radius);
                    Pixel c = f>.82f ? outline : f>.49f ? shadow : f>.1f ? mid :
                              f<-.84f ? shadow : f<-.63f ? shine : light;
                    if (t>.87f && f<0) c = rose;
                    // 앞쪽 두 가닥은 얼굴과 팔을 가리지 않도록 관자놀이에서 시작.
                    if (layer && (d < 9 || y > d*.68f)) continue;
                    put(layer,-d,y,c);
                }
            }
        }
        // 귀 끝이 조금씩 흔들린다. 먼 쪽 귀는 머리 뒤로 숨긴다.
        for (int nearEar = 0; nearEar <= 1; ++nearEar)
        {
            const int height = nearEar ? 24 : 21;
            for (int j=0; j<height; ++j)
            {
                const float t = float(j)/height;
                const float half = 1+8*t;
                const int center = int((nearEar ? -15+9*t : 9-5*t) + (1-t)*2*std::sin(phase));
                for (int x=-int(half); x<=int(half); ++x)
                {
                    const float u = x/half;
                    Pixel c = std::abs(u)>.84f ? outline : u<-.55f ? mid : shine;
                    if (nearEar && j>6 && j<height-4 && u>-.24f && u<.59f)
                        c = j<14 ? rose : shadow;
                    put(nearEar,center+x,j-height-4,c);
                }
            }
        }
    }
    return foxHair.LoadRGBA(device,stride,Height*4,reinterpret_cast<const BYTE*>(atlas.data()),L"Fox hair");
}

void Player::DrawPose(SpriteRenderer& r, const SpriteTint& tint, const Texture& sheet,
                      const UvRect& uv, float rotation, float specialX, float specialY, float breath, float bow) const
{
    const bool isSpecial = &sheet == &specialTexture;
    const bool wallLeap = &sheet == &wallJumpTexture;
    const bool flip = facingLeft != wallLeap;
    const float size = isSpecial ? 362*.52f*Scale : DrawSize;
    const float x = std::round(feetX - (isSpecial ? specialX : DrawPivotX));
    const float y = std::round(feetY - (isSpecial ? specialY : DrawPivotY));
    Head head{};
    if (awakened)
    {
        const int index = int(std::round(uv.u/uv.width)) + int(std::round(uv.v/uv.height))*4;
        auto select = [&](const Texture& texture, const auto& poses)
        {
            if (&sheet == &texture && index >= 0 && index < int(std::size(poses))) head = poses[index];
        };
        select(idleTexture,idle);
        select(deathTexture,recovery);
        select(runTexture,run);
        select(jumpTexture,jump);
        select(doubleJumpTexture,spin);
        select(throwTexture,throwing);
        select(airThrowTexture,airThrowPoses);
        select(airSlashTexture,airSlash);
        select(attackTexture,combo);
        select(dashTexture,dash);
        select(wallClingTexture,cling);
        select(wallJumpTexture,wall);
        select(hurtGroundTexture,hurt);
        select(hurtAirTexture,hurtAir);
        select(blinkOutTexture,blinkOut);
        select(blinkInTexture,blinkIn);
        select(specialTexture,special);
    }
    // Kneeling pose: head pivots at the neck, while the planted hand and knee stay fixed.
    const bool kneeling = &sheet==&deathTexture && uv.u==.25f && (breath!=0 || bow!=0);
    const float side = flip ? -1.f : 1.f;
    const float neckX = x+size*.5f+side*15*Scale;
    const float neckY = y+117*Scale;
    const float angle = side*bow;
    auto headX = [&](float px,float py) {
        return neckX+(px-neckX)*std::cos(angle)-(py-neckY)*std::sin(angle);
    };
    auto headY = [&](float px,float py) {
        return neckY+(px-neckX)*std::sin(angle)+(py-neckY)*std::cos(angle)+breath;
    };
    auto hair = [&](int layer)
    {
        if (!head.x) return;
        const bool mirror = flip != wallLeap;
        const float dx = (head.x*.01f-.5f)*size*(flip ? -1 : 1);
        const float dy = (head.y*.01f-.5f)*size;
        const float baseX = x+size*.5f+dx*std::cos(rotation)-dy*std::sin(rotation);
        const float baseY = y+size*.5f+dx*std::sin(rotation)+dy*std::cos(rotation);
        const float hx = kneeling ? headX(baseX,baseY) : baseX;
        const float hy = kneeling ? headY(baseX,baseY) : baseY;
        const float a = rotation+angle+(mirror ? -head.angle : head.angle);
        const float ox = (Width*.5f-RootX)*Scale*(mirror ? -1 : 1);
        const float oy = (Height*.5f-RootY)*Scale;
        const int frame = int(hairTime * Frames/.8f)%Frames;
        const bool flowing = state != State::Idle && state != State::WallCling && state != State::Hurt;
        const UvRect region{float(frame)/Frames, (flowing ? .5f : 0.f)+layer*.25f, 1.f/Frames, .25f};
        r.Draw(foxHair, hx+ox*std::cos(a)-oy*std::sin(a)-Width*Scale*.5f,
               hy+ox*std::sin(a)+oy*std::cos(a)-Height*Scale*.5f,
               Width*Scale,Height*Scale,mirror,region,a,tint);
    };
    r.SetSmooth(true);
    hair(0);
    if (isSpecial) r.SetSmooth(false);
    if (kneeling)
    {
        auto part = [&](float sx,float sy,float w,float h,bool face,float offset)
        {
            const float cx = x+size*.5f+side*(sx+w*.5f-PivotX)*Scale;
            const float cy = y+(sy+h*.5f)*Scale;
            const UvRect crop{uv.u+sx/768.f,sy/192.f,w/768.f,h/192.f};
            r.Draw(sheet,(face ? headX(cx,cy) : cx)-w*Scale*.5f,
                   (face ? headY(cx,cy) : cy+offset)-h*Scale*.5f,
                   w*Scale,h*Scale,flip,crop,face ? angle : 0.f,tint);
        };
        part(0,137,192,55,false,0);
        part(0,108,121,32,false,breath);
        part(121,131,71,9,false,breath);
        part(0,0,119,116,true,0);
        part(118,0,74,131,true,0);
    }
    else r.Draw(sheet,x,y,size,size,flip,uv,rotation,tint);
    if (isSpecial) r.SetSmooth(true);
    hair(1);
    r.SetSmooth(false);
}
