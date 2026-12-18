#pragma once
#include "Game/UI/KunaiSelector.h"
#include "Game/UI/StaminaBar.h"
#include "Game/Enemies/Enemy.h"
#include "Game/UI/HealthBar.h"

class GameHUD
{
public:
    bool Initialize(ID3D11Device* device) { return kunaiSelector.Initialize(device) && healthBar.Initialize(device); }
    void Update(float dt, KunaiKind kind, float value) { kunaiSelector.Update(dt, kind, value); }
    void Draw(SpriteRenderer& renderer, const Texture& white, float width, float height,
              const StaminaBar& stamina, const KunaiResources& resources, const EnemyList& enemies, float healthRatio, bool awakened = false) const;
private:
    KunaiSelector kunaiSelector;

    HealthBar healthBar;
};
