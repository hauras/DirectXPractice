#include "Game/Game.h"
#include "Game/Enemies/Boss/InkPainter.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>

void Game::Draw(SpriteRenderer& spriteRenderer) const
{
    if (inMenu)
    {
        spriteRenderer.SetCameraOffset(0,0);
        menu.Draw(spriteRenderer, fadeTexture);
        return;
    }
    if (prelude.Active() || awakening.Rising())
    {
        prelude.Draw(spriteRenderer,fadeTexture,enemyResources,player,level,camera,awakening,screenWidth,screenHeight);
        if (paused) menu.Draw(spriteRenderer,fadeTexture);
        return;
    }
    if (ending.Active() && !ending.Dissolving())
    {
        spriteRenderer.SetCameraOffset(0,0);
        ending.Draw(spriteRenderer,fadeTexture,enemyResources.ringTexture,screenWidth,screenHeight);
        return;
    }
    if (cutscene.IsPlaying())
    {
        cutscene.Draw(spriteRenderer, screenWidth, screenHeight);
        return;
    }

    DrawWorld(spriteRenderer);
    spriteRenderer.SetZoom(1.f);
    spriteRenderer.SetCameraOffset(0.f,0.f);
    DrawOverlay(spriteRenderer);
}

void Game::DrawWorld(SpriteRenderer& spriteRenderer) const
{
    camera.Apply(spriteRenderer);
    if (IntroducingPainter())
        spriteRenderer.SetZoom(painterIntro.Zoom());
    level.Draw(spriteRenderer, camera.X(), camera.Y(), screenWidth, screenHeight);
    if (const auto* point = level.Shrine())
        shrine.Draw(spriteRenderer, point->x, point->y);
    if (inEntrance)
    {
        const float dim = std::min(1.0f, (BossBase::EntranceTime - introTime) / 0.6f);
        const SpriteTint dusk{0.04f, 0.01f, 0.1f, 1, 0.42f * dim};
        spriteRenderer.Draw(fadeTexture, camera.X() - 12, camera.Y() - 12, screenWidth + 24, screenHeight + 24,
                            false, {}, 0, dusk);
    }
    for (const auto& door : level.GetDoors())
    {
        const bool hunt = HuntProgress() >= 0 && door.name == "east";
        if ((inEntrance && !IntroducingPainter()) || (!door.requiresClear && !hunt))
            continue;
        const float x = (door.area.left + door.area.right) * 0.5f;
        if (DoorLocked(door))
        {
            SpriteTint seal;
            seal.g = seal.b = 0.15f;
            const bool shrineDoor = level.Rules().finale;
            if (shrineDoor)
            {
                seal.fill = 1.f;
                seal.r = .94f;
                seal.b = .46f;
            }
            const float size = shrineDoor ? 50.f : 72.f;
            spriteRenderer.Draw(enemyResources.ringTexture, x - size*.5f,
                                shrineDoor ? door.area.top + 8 : door.area.bottom - 100,
                                size, size, false, UvRect{}, 0.0f, seal);
        }
        else
        {
            spriteRenderer.Draw(enemyResources.markTexture, x - 24, door.area.bottom - 88, 48, 48, false,
                                {0, 0, 1.0f / 3.0f, 1});
        }
    }
    for (const std::unique_ptr<Enemy>& enemy : enemies)
    {
        if (forestDialogue.IsPlaying())
            forestDialogue.DrawEnemy(spriteRenderer, *enemy);
        else if (inEntrance && enemy->IsBoss())
            enemy->DrawEntrance(spriteRenderer, introTime);
        else
            enemy->Draw(spriteRenderer);
    }
    awakening.DrawTails(spriteRenderer, fadeTexture, player);
    player.Draw(spriteRenderer);
    awakening.DrawStar(spriteRenderer, fadeTexture);
    foxKunai.Draw(spriteRenderer, fadeTexture, kunaiResources, enemies, level);
    DrawChain(spriteRenderer);
    kunai->Draw(spriteRenderer);      // 캐릭터 앞에 보이게
    plumBurst.Draw(spriteRenderer);  // 터지는 빛은 맨 위에

}

void Game::DrawOverlay(SpriteRenderer& spriteRenderer) const
{
    if (ending.Active())
        ending.Draw(spriteRenderer,fadeTexture,enemyResources.ringTexture,screenWidth,screenHeight);
    else if (forestDialogue.IsPlaying())
        forestDialogue.Draw(spriteRenderer, fadeTexture, screenWidth, screenHeight);
    else if (inEntrance)
    {
        SpriteTint bars;
        bars.r = bars.g = bars.b = 0;
        bars.fill = 1;
        const float h = 70 * std::min(1.0f, (BossBase::EntranceTime - introTime) / 0.35f);
        spriteRenderer.Draw(fadeTexture, 0, 0, screenWidth, h, false, {}, 0, bars);
        spriteRenderer.Draw(fadeTexture, 0, screenHeight - h, screenWidth, h, false, {}, 0, bars);
        if (IntroducingPainter())
            painterIntro.Draw(spriteRenderer,enemyResources.stroke,screenWidth,screenHeight);
    }
    else if (!paused)
    {
        hud.Draw(spriteRenderer, fadeTexture, screenWidth, screenHeight, stamina, kunaiResources, enemies, player.GetHealthRatio(), player.IsAwakened());
        for (const auto& e : enemies)
        {
            const auto* painter = dynamic_cast<const InkPainter*>(e.get());
            if (!painter || painter->Hint()<0) continue;
            const auto& hint = painterHints[painter->Hint()];
            const float width = hint.Width()*.68f;
            spriteRenderer.Draw(fadeTexture,(screenWidth-width)*.5f-16,screenHeight-99,width+32,34,
                                false,{},0,{.05f,.01f,.09f,1,.85f});
            hint.Draw(spriteRenderer,(screenWidth-width)*.5f,screenHeight-97,.68f,512,1);
        }
        const int tip = tutorialTime > 0 && !player.IsDead() ? int((28.f-tutorialTime)/4.f) : -1;
        menu.DrawNotice(spriteRenderer,fadeTexture,notice,noticeTime,tip);
        if (!fade.Active() && !player.IsDead() && !awakening.Presenting())
        {
            const float x = player.GetFeetX();
            const auto* door = player.CanUseDoor() ? level.FindDoorAt(x,player.GetFeetY()) : nullptr;
            const bool atChasm = level.Rules().InDashHint(x);  // 맵의 hint dash 구간
            const bool bossFight = std::any_of(enemies.begin(), enemies.end(),
                                               [](const auto& enemy) { return enemy->IsBoss(); });
            const int hunt = HuntProgress();
            if (hunt >= 0 && (!door || door->automatic || DoorLocked(*door) ||
                              (door->name == entranceDoor && noticeTime > 0)))
                hud.DrawHunt(spriteRenderer,fadeTexture,screenWidth,hunt);
            else if (player.CanUseDoor() && !bossFight && (!door || door->name != entranceDoor || noticeTime <= 0))
                hud.DrawTravelHint(spriteRenderer,fadeTexture,screenWidth,door,!enemies.empty(),atChasm);
        }
        if (!player.IsDead())
            awakening.DrawUI(spriteRenderer, fadeTexture, screenWidth, screenHeight);
    }

    // 방 바꾸기: 화면 전체를 검게 덮는다 (UI까지 덮는다).
    const float darkness = fade.Darkness();
    if (darkness > 0.0f)
    {
        SpriteTint black;
        black.r = 0.0f;
        black.g = 0.0f;
        black.b = 0.0f;
        black.fill = 1.0f;
        black.opacity = darkness;
        spriteRenderer.Draw(fadeTexture, 0.0f, 0.0f, screenWidth, screenHeight, false, UvRect{}, 0.0f, black);
    }
    if (paused)
        menu.Draw(spriteRenderer,fadeTexture);
}
