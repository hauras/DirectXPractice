#include "Game/UI/GameHUD.h"
#include "Graphics/SpriteRenderer.h"

bool GameHUD::Initialize(ID3D11Device* device)
{
    return hunt[0].Prepare(device,L"출구 봉인   ·   요괴 처치   0 / 2") &&
        hunt[1].Prepare(device,L"출구 봉인   ·   요괴 처치   1 / 2") &&
        hunt[2].Prepare(device,L"봉인 해제   ·   오른쪽 문으로 이동") &&
        kunaiSelector.Initialize(device) && healthBar.Initialize(device) &&
        enterDoor.Prepare(device,L"[ W / ↑ ]  문 통과") &&
        sealedDoor.Prepare(device,L"남은 요괴를 모두 처치하면 봉인이 풀린다") &&
        crossing.Prepare(device,L"들보에 쿠나이를 던지고  R  로 돌진");
}

void GameHUD::DrawHunt(SpriteRenderer& r, const Texture& white, float width, int progress) const
{
    const auto& text = hunt[progress];
    const float w = text.Width()*.72f, x = (width-w)*.5f+145.f;
    r.Draw(white,x-20,32,w+40,43,false,{},0,{.06f,.02f,.11f,1,.9f});
    const SpriteTint color = progress==2 ? SpriteTint{.65f,.85f,1,1,1} : SpriteTint{1,.32f,.48f,1,1};
    r.Draw(white,x-20,32,4,43,false,{},0,color);
    text.Draw(r,x,37,.72f,512,1);
}

void GameHUD::DrawTravelHint(SpriteRenderer& r, const Texture& white, float width,
                             const Level::Door* door, bool enemiesRemain, bool atChasm) const
{
    const TextRenderer* label = nullptr;
    if (atChasm)
        label = &crossing;
    else if (door && !door->automatic)
        label = door->requiresClear && enemiesRemain ? &sealedDoor : &enterDoor;
    if (!label) return;
    // 왼쪽 체력바와 오른쪽 자동 저장 알림 사이에 배치한다.
    const float w = label->Width()*.68f, x = (width-w)*.5f+145.f;
    r.Draw(white,x-18,32,w+36,42,false,{},0,{.06f,.02f,.11f,1,.86f});
    label->Draw(r,x,38,.68f,512,1);
}

void GameHUD::Draw(SpriteRenderer& spriteRenderer, const Texture& fadeTexture,
                   float screenWidth, float screenHeight, const StaminaBar& stamina,
                   const KunaiResources& kunaiResources, const EnemyList& enemies, float healthRatio, bool awakened) const
{
    healthBar.Draw(&spriteRenderer, healthRatio);
    stamina.Draw(spriteRenderer);
    kunaiSelector.Draw(spriteRenderer, kunaiResources, screenHeight, awakened);
    for (const auto& enemy : enemies)
    {
        if (!enemy->IsBoss() || enemy->IsDead())
            continue;
        const float width = screenWidth * 0.48f;
        const float x = (screenWidth - width) * 0.5f;
        SpriteTint bar{0.12f, 0.05f, 0.18f, 1, 1};
        spriteRenderer.Draw(fadeTexture, x - 3, screenHeight - 39, width + 6, 15, false, {}, 0, bar);
        bar = {0.87f, 0.18f, 0.33f, 1, 1};
        spriteRenderer.Draw(fadeTexture, x, screenHeight - 36, width * enemy->HealthRatio(), 9, false, {}, 0, bar);
    }
}
