#include "Game/Characters/Player.h"
#include "Game/Characters/PlayerTuning.h"
#include "Graphics/SpriteRenderer.h"
#include <cmath>

namespace
{
    // 362px 칸의 발 중심. 공중은 무릎을 당겨도 몸통 높이를 유지한다.
    struct Pivot { int x, y; };
    constexpr Pivot pivots[][4] = {
        {{170,305},{122,305},{124,305},{171,305}},
        {{169,301},{155,300},{190,301},{186,301}},
        {{180,300},{152,300},{134,300},{165,300}},
        {{205,308},{172,316},{181,336},{176,307}},
        {{171,301},{129,299},{141,301},{188,301}},
        {{181,298},{188,309},{182,325},{175,325}}
    };

    void Pose(SpriteRenderer& r, const Texture& texture, int row, int col,
              float x, float y, bool left, const SpriteTint& tint)
    {
        const auto pivot = pivots[row][col];
        constexpr float scale = .30f;
        // 발도술의 검 끝이 다음 칸 왼쪽 여백까지 나온다.
        const int trim = row == 4 && col == 2 ? 9 : 0;
        const int width = 362 - trim + (row == 4 && col == 1 ? 9 : 0);
        const float origin = float(left ? width-pivot.x+trim : pivot.x-trim);
        const UvRect uv{(362*col+trim)/1448.f,(row%3)/3.f,width/1448.f,1.f/3};
        r.Draw(texture,std::round(x-origin*scale),std::round(y-pivot.y*scale),
               width*scale,362*scale,left,uv,0,tint);
    }
}

float Player::TailFlare() const
{
    if (!slashActive || foxSlash < 0) return 0;
    const float strength = foxSlash == 2 || foxSlash == 5 ? 1.f : .46f;
    return strength * std::sin(3.14159f * std::min(1.f,slashTime/.19f));
}

void Player::DrawFoxAttack(SpriteRenderer& r, const SpriteTint& tint) const
{
    const int row = strike == Strike::Combo ? attackHit : strike == Strike::Air ? 3 :
                    strike == Strike::QuickDraw ? 4 : 5;
    int col = attackFrame - PlayerTuning::AttackFirstFrame[attackHit];
    // 2타의 마지막 게임 프레임을 돌려베기와 회수로 나눈다.
    if (row == 1 && col == 2 && attackFrameTime >= .04f) col = 3;
    r.SetSmooth(true);
    Pose(r,row < 3 ? foxCombo : foxSpecial,row,col,feetX,feetY,facingLeft,tint);
    r.SetSmooth(false);
}

void Player::DrawEcho(SpriteRenderer& r) const
{
    if (echoTime < 0) return;
    const float t = std::min(1.f,echoTime/EchoDelay);
    const float alpha = .76f*std::min(1.f,(.22f-echoTime)/.11f);
    const float x = echoX+(echoLeft ? 1 : -1)*(52-21*t);
    r.SetSmooth(true);
    r.SetAdditive(true);
    Pose(r,foxSpecial,4,echoTime < .055f ? 0 : echoTime < .135f ? 1 : 2,
         x,echoY-14,echoLeft,{1,.46f,.86f,.78f,alpha});
    if (echoTime >= EchoDelay)
        r.Draw(slashTexture,echoX-(echoLeft ? 118 : 46),echoY-146,164,51,
               echoLeft,{.25f,0,.25f,1},echoLeft ? .14f : -.14f,{1,.43f,.88f,.65f,alpha});
    r.SetAdditive(false);
    r.SetSmooth(false);
}

void Player::DrawFoxSlash(SpriteRenderer& r, bool behind) const
{
    const int col = slashTime < .03f ? 0 : slashTime < .08f ? 1 : slashTime < .13f ? 2 : 3;
    const float dir = slashFacingLeft ? -1.f : 1.f;
    const float t = slashTime/.19f;
    r.SetSmooth(true);
    r.SetAdditive(true);
    auto arc = [&](int row,float dx,float dy,float w,float h,float angle)
    {
        const UvRect uv{col*.25f,row/3.f,.25f,1.f/3};
        for (int i=2;i>=0;--i)
        {
            const float scale = 1.f+i*.045f;
            const SpriteTint tint = i ? SpriteTint{1,.12f,.48f,1,.48f} : SpriteTint{1,.74f,.96f,.48f,.96f};
            r.Draw(slashTexture,slashFeetX+dir*dx-w*scale*.5f,slashFeetY+dy-h*scale*.5f,
                   w*scale,h*scale,slashFacingLeft,uv,dir*(angle+i*.045f),tint);
        }
    };
    switch (foxSlash)
    {
    case 0:
        if (!behind) arc(0,50,-57,136,100,-.03f);
        break;
    case 1:
        if (behind) arc(0,45,-93,163,131,.82f);
        else arc(0,37,-100,177,126,-.76f);
        break;
    case 2:
    case 5:
        if (behind) arc(2,0,-60,227,98,0);
        else
        {
            for (int i=-1;i<=1;i+=2)
                arc(0,71.f*i,-48,100,87,-i*.86f);
        }
        break;
    case 3:
        if (!behind) arc(1,48,-47,146,119,3.14f+.53f*t);
        break;
    case 4:
        if (!behind) arc(0,30,-46,176,47,0);
        break;
    }
    r.SetAdditive(false);
    r.SetSmooth(false);
}
