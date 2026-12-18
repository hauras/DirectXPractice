#pragma once
#include "Game/UI/KunaiSelector.h"
#include "Game/UI/StaminaBar.h"
#include "Game/Enemies/Enemy.h"
#include "Game/UI/HealthBar.h"
#include "Graphics/TextRenderer.h"

class GameHUD
{
public:
    bool Initialize(ID3D11Device* device);
    void DrawHunt(SpriteRenderer& r, const Texture& white, float width, int progress) const;
    void DrawTravelHint(SpriteRenderer& renderer, const Texture& white, float width,
                        const Level::Door* door, bool enemiesRemain, bool atChasm) const;
    void Update(float dt, KunaiKind kind, float value) { kunaiSelector.Update(dt, kind, value); }
    void Draw(SpriteRenderer& renderer, const Texture& white, float width, float height,
              const StaminaBar& stamina, const KunaiResources& resources, const EnemyList& enemies, float healthRatio, bool awakened = false) const;
private:
    TextRenderer enterDoor, sealedDoor, crossing;
    TextRenderer hunt[3];
    KunaiSelector kunaiSelector;

    HealthBar healthBar;
};
