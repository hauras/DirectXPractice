#include "Game/UI/GameHUD.h"
#include "Graphics/SpriteRenderer.h"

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
