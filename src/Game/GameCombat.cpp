#include "Game/Game.h"
#include "Core/Input.h"
#include "Game/Combat.h"
#include "Game/Enemies/Boss/InkPainter.h"
#include "Game/Enemies/Boss/InkTiger.h"
#include <algorithm>

namespace
{
    constexpr float HitStopTime = .05f;
    constexpr float SlowMotionTime = .3f;
}

void Game::RecordCombat(float dt, bool tookDamage)
{
    comboTime = std::max(0.f,comboTime-dt);
    if (comboTime <= 0) combo = 0;
    const int before = HuntProgress();
    for (auto& enemy : enemies)
    {
        bool killed;
        const int hits = enemy->ConsumePlayerHits(killed);
        if (!hits) continue;
        combo += hits;
        comboTime = 2.f;
        record.bestCombo = std::max(record.bestCombo,combo);
        if (!killed) continue;
        ++record.kills;
        if (!enemy->IsBoss())
        {
            chain.remaining = 1.f;
            chain.linkTimeout = 1.f;
        }
        if (int* count = record.HuntCount(level.Rules().hunt))
            *count = std::min(RunRecord::Goal, *count + 1);
    }
    if (tookDamage)
    {
        combo = 0;
        chain.remaining = chain.linkTimeout = 0;
        chain.links = 0;
        if (kunai->IsChain()) kunai->Remove();
    }
    if (player.IsDead()) ++record.deaths;
    if (before >= 0 && before < RunRecord::Goal && HuntProgress() == RunRecord::Goal)
        gameAudio->Play(inkStickSound,.8f,1.5f);
}

void Game::FinishTigerReversal()
{
    player.RecoverAwakeningHealth();
    for (auto& enemy : enemies)
        if (auto* tiger = dynamic_cast<InkTiger*>(enemy.get()))
            tiger->OnAwakeningBlast(player.GetFeetX());
}

void Game::UpdateWorld(const Input& input, float deltaTime)
{
    if (!player.IsDead() && awakening.Update(deltaTime, bufferedAwakening, player, enemies, level, plumBurst))
        camera.Shake(.15f);
    bufferedAwakening = false;
    player.SetCamera(camera.X(), camera.Y());
    level.UpdatePendulums(deltaTime);
    UpdateChain(input,deltaTime);
    player.Update(input, deltaTime, *kunai, stamina);
    const bool executed = player.ConsumeExecution(chain.x,chain.y);
    if (executed)
    {
        chain.cut = ChainState::CutTime;
        stamina.Add(16.f);
        awakening.Charge(15);
    }
    if (player.IsDead())
        return;
    if (const auto* point = level.Shrine())
    {
        if (shrine.Update(deltaTime, player.GetFeetX() - point->x, player.GetFeetY() - point->y))
        {
            player.RestoreHealth();
            SaveGame();
        }
    }
    const auto* hazard = level.FindHazardAt(player.GetFeetX(), player.GetFeetY());
    if (!hazard)
        hazard = level.HitPendulum(player.GetFeetX(), player.GetFeetY(),
                                    player.GetBodyHalfWidth(), player.GetBodyHeight());
    if (hazard)
    {
        chain = {};
        player.EnterRoom(hazard->safeX, hazard->safeY);
        kunai = CreateKunai(KunaiKind::Normal, kunaiResources);
        foxKunai.Reset();
        camera.Snap(player, level, screenWidth, screenHeight);
        camera.Shake();
        return;
    }

    // 주인공이 쿠나이를 놓았으면 종류에 맞는 쿠나이를 새로 만들어 던진다.
    // 중앙 쿠나이만 돌진에 사용하고, 이전 각성 투척의 후속 공격은 유지한다.
    Player::ThrowRequest request;
    if (player.ConsumeThrow(request))
    {
        chain.remaining = chain.linkTimeout = 0;
        chain.links = 0;
        foxKunai.Retire(std::move(kunai));
        kunai = CreateKunai(request.kind, kunaiResources, request.awakened);
        kunai->ThrowAt(request.startX, request.startY, request.startX + request.directionX,
                       request.startY + request.directionY, level, enemies);
        foxKunai.Spread(*kunai, kunaiResources);
        if (request.dashOnStick)
            kunai->RequestDash();
    }

    // 적을 먼저 움직여야, 적에게 박힌 쿠나이가 이번 프레임의 적 위치를 따라간다.
    for (const std::unique_ptr<Enemy>& enemy : enemies)
    {
        enemy->Update(deltaTime, player.GetFeetX(), player.GetFeetY());
    }
    RemoveGoneEnemies();
    // 순회가 끝난 뒤 소환수를 추가한다. 방을 나갈 때 남을 보스 포인터는 저장하지 않는다.
    InkPainter* painter = nullptr;
    for (const auto& e : enemies)
        if (e->IsBoss()) { painter = dynamic_cast<InkPainter*>(e.get()); break; }
    if (painter) painter->SyncArena(level,enemies,player.GetFeetY());

    plumBurst.Update(deltaTime);
    stamina.Update(deltaTime);
    const bool wasFlying = kunai->IsFlying();
    const auto foxHit = foxKunai.Update(*kunai, deltaTime, level, enemies, plumBurst);
    if (kunai->IsChain() && (kunai->IsStuck() ||
        (kunai->IsStuckInEnemy() && kunai->GetStuckEnemy()->IsDead())))
        kunai->Remove();
    if (wasFlying && painter && kunai->HitStone())
    {
        painter->BreakStone(level);
        plumBurst.Spawn(kunai->GetSurfaceX(),kunai->GetSurfaceY(),2);
        kunai->Remove();
        camera.Shake(.12f);
    }
    if (wasFlying && kunai->IsStuck())
        gameAudio->Play(stickSound, 0.88f);
    else if (wasFlying && kunai->IsStuckInEnemy())
        gameAudio->Play(inkStickSound, 0.68f);

    // 판정: 몸 밀어내기 → 칼 맞히기 → 적 할퀴기. 숫자와 규칙은 Game/Combat.cpp
    // 칼을 먼저 본다: 같은 순간이면 주인공 칼이 이기고, 맞은 적의 할퀴기는 끊긴다.
    Combat::PushEnemiesOutOfPlayer(player, enemies);
    const Combat::HitFeedback attack = Combat::ResolvePlayerAttack(player, enemies, plumBurst, stamina);
    const float healthBefore = player.GetHealthRatio();
    const Combat::HitFeedback hurt = Combat::ResolveEnemyAttacks(player, enemies, stamina);
    const Combat::HitFeedback blast = Combat::ResolveKunaiExplosion(*kunai, enemies, plumBurst);
    const auto previousKills = record.kills;
    RecordCombat(deltaTime,player.GetHealthRatio() < healthBefore);
    const bool chainKill = chain.links>0 && record.kills>previousKills;
    const bool continuing = (executed || chainKill) && ChainTarget()!=nullptr;
    if (executed || chainKill)
    {
        const bool finale = executed && !continuing;
        const float pitch[] = {1.f,1.12246f,1.25992f,1.49831f,1.68179f};
        gameAudio->Play(finale ? chainFinish : chainCut,finale ? .95f : .76f,
                        finale ? 1.f : pitch[std::min(chain.links,4)],0);
        if (executed)
        {
            hitStopRemaining = std::max(hitStopRemaining,finale ? .085f : .04f);
            if (finale) slowMotionRemaining = .30f;
            camera.Shake(finale ? .16f : .085f);
        }
    }
    if (painter && painter->IsDead() && !player.IsDead())
    {
        level.seals.clear();
        kunai->Remove();
        camera.Shake(.22f);
        plumBurst.Spawn(painter->GetFeetX(),painter->GetFeetY()-80,3);
        ending.Begin(*gameAudio,device,record,static_cast<long long>(playTime));
        cleared = true;
        clearSaved = SaveGame();
        return;
    }
    hitStopRemaining = std::max({hitStopRemaining, continuing ? std::min(attack.hitStop,.04f) : attack.hitStop, hurt.hitStop, blast.hitStop, foxHit.hitStop});
    camera.Shake(std::max({attack.shake, hurt.shake, blast.shake, foxHit.shake}));
    if (hurt.perfectDodge)
    {
        slowMotionRemaining = SlowMotionTime;
    }

    if (!player.IsDead())
    {
        awakening.Charge(attack.foxCharge + (hurt.perfectDodge ? 15 : 0));
        if (!tigerReversalPlayed && level.Rules().awakenTrigger)
        {
            for (const auto& enemy : enemies)
                if (enemy->IsBoss() && !enemy->IsDead() && enemy->HealthRatio() <= .5f)
                {
                    chain = {};
                    tigerReversalPlayed = true;
                    prelude.Begin(player,*enemy,level,awakening.Unlocked());
                    kunai->Remove();
                    foxKunai.Reset();
                    hitStopRemaining = slowMotionRemaining = 0;
                    buffered = {};
                    bufferedAwakening = false;
                    return;
                }
        }
    }

    if (player.ConsumeImpact())
    {
        camera.FollowDash();
        gameAudio->Play(blinkSound, executed ? .34f : .72f);
        if (!executed)
        {
            hitStopRemaining = std::max(hitStopRemaining,chain.links>0 ? .025f : HitStopTime);
            camera.Shake();
        }
    }
}

void Game::RemoveGoneEnemies()
{
    // 다 흩어진 적은 목록에서 뺀다.
    for (auto it = enemies.begin(); it != enemies.end(); )
    {
        if ((*it)->IsGone())
        {
            kunai->ForgetEnemy(it->get());  // erase 전에: 이 적에 박힌 쿠나이도 없앤다
            foxKunai.ForgetEnemy(it->get());
            player.ForgetEnemy(it->get());
            it = enemies.erase(it);        // 빼고, 그 다음 적을 받는다
        }
        else
        {
            ++it;                          // 안 뺐으면 다음 적으로
        }
    }
}
