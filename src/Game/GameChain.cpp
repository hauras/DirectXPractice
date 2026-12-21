#include "Game/Game.h"
#include "Core/Input.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <cmath>

const Enemy* Game::ChainTarget() const
{
    if (chain.remaining<=0 || !player.CanChain()) return nullptr;
    // A manual throw always owns R until it is spent or its target dies.
    if (kunai->IsActive() && !(kunai->IsStuckInEnemy() && kunai->GetStuckEnemy()->IsDead()))
        return nullptr;
    const float x = player.GetFeetX(), y = player.GetFeetY()-player.GetBodyHeight()*.5f;
    const Enemy* target = nullptr;
    float best = 481.f;
    for (const auto& enemy : enemies)
    {
        if (enemy->IsDead() || enemy->IsBoss() || enemy->IsDamageLocked()) continue;
        const float ex = enemy->GetFeetX(), ey = enemy->GetFeetY()-enemy->GetBodyHeight()*.5f;
        const float distance = std::hypot(ex-x,ey-y);
        if (distance<1 || distance>480 || ex<camera.X() || ex>camera.X()+screenWidth ||
            ey<camera.Y() || ey>camera.Y()+screenHeight || level.IsPathBlocked(x,y,ex,ey)) continue;
        float landingX,side;
        if (!player.FindDashLanding(*enemy,landingX,side)) continue;
        const float score = distance - (enemy->GetMarkCount()>0 ? 120.f : 0.f);
        if (score<best)
        {
            target = enemy.get();
            best = score;
        }
    }
    return target;
}

void Game::UpdateChain(const Input& input,float dt)
{
    chain.cut = std::max(0.f,chain.cut-dt);
    chain.linkTimeout = std::max(0.f,chain.linkTimeout-dt);
    if (chain.linkTimeout<=0) chain.links = 0;
    if (chain.remaining<=0) return;
    if (input.WasPressed('R') && !input.WasRightClicked())
    {
        if (const Enemy* target = ChainTarget())
        {
            const float x = player.GetFeetX(), y = player.GetFeetY()-player.GetBodyHeight()*.5f;
            const float tx = target->GetFeetX(), ty = target->GetFeetY()-target->GetBodyHeight()*.5f;
            kunai = CreateKunai(KunaiKind::Normal,kunaiResources,player.IsAwakened());
            kunai->ThrowChain(x,y,tx-x,ty-y);
            ++chain.links;
            chain.linkTimeout = .65f;
            gameAudio->Play(chainFlight,.86f,1.f+.085f*std::min(4,chain.links-1),0);
            chain.remaining = 0;
            return;
        }
    }
    chain.remaining = std::max(0.f,chain.remaining-dt);
}

void Game::DrawChain(SpriteRenderer& r) const
{
    const Enemy* next = ChainTarget();
    const Enemy* stuck = kunai->GetStuckEnemy();
    auto canFinish = [&](const Enemy& enemy)
    {
        float x,side;
        return enemy.CanExecute() && player.FindDashLanding(enemy,x,side) &&
               enemy.IsFacingLeft()==(side>0) && !enemy.BlocksAttackFrom(x);
    };
    const bool finish = stuck && !kunai->IsChain() && !player.IsDashing() && canFinish(*stuck);
    if (const Enemy* target = finish ? stuck : next)
    {
        const bool lethal = canFinish(*target);
        const auto& label = lethal ? executeHint : chainHint;
        const float x = target->GetFeetX(), y = target->GetFeetY()-target->GetBodyHeight()-54;
        const float width = label.Width()*.52f;
        const SpriteTint color = lethal ? SpriteTint{1,.31f,.51f,1,1} : SpriteTint{.62f,.81f,1,1,1};
        r.Draw(fadeTexture,x-width*.5f-6,y,width+12,24,false,{},0,{.07f,.03f,.12f,1,.9f});
        r.Draw(fadeTexture,x-width*.5f-6,y+23,(width+12)*(finish ? 1.f : chain.remaining),2,false,{},0,color);
        label.Draw(r,x-width*.5f,y,.52f,64,1);
    }
    if (chain.cut<=0) return;
    const float t = 1-chain.cut/.23f;
    // Ink follows the diagonal cut, then separates into falling droplets.
    const float reach = t*(2-t);
    for (int i=0;i<18;++i)
    {
        const float a = i*2.4f;
        const float d = (30+(i*37)%68)*reach;
        const float x = chain.x+std::cos(a)*d;
        const float y = chain.y-std::abs(std::sin(a))*d*.86f+27*t*t;
        const float size = (3+i%5)*(1-.62f*t);
        r.Draw(fadeTexture,x,y,size*1.55f,size,false,{},a,{.115f,.055f,.18f,1,1-t*t});
        r.Draw(fadeTexture,x,y,size*.76f,1,false,{},a,{.69f,.51f,.91f,1,1-t});
    }
    const float span = 110+95*t;
    r.SetAdditive(true);
    for (float angle : {-.48f,.75f})
    {
        r.Draw(enemyResources.aimLine,chain.x-span*.5f,chain.y-2,span,4,false,{},angle,
               {1,.12f,.38f,1,1-t});
        r.Draw(fadeTexture,chain.x-span*.45f,chain.y-.6f,span*.9f,1.2f,false,{},angle,
               {1,.88f,.96f,1,1-t});
    }
    r.SetAdditive(false);
}
