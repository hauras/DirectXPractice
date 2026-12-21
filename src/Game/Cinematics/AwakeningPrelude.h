#pragma once
#include "Game/Cinematics/Dialogue.h"
#include "Game/Enemies/Enemy.h"

class Player;
class Camera2D;
class Awakening;

// 첫 각성 직전의 전장 연출. 월드 업데이트가 멈춘 동안만 두 캐릭터를 움직인다.
class AwakeningPrelude
{
public:
    bool Prepare(ID3D11Device* device, Audio& audio);
    void Begin(Player& player, const Enemy& tiger, const Level& level, bool repeat);
    bool Repeat() const { return repeated; }
    void AdvanceRise(float dt, float progress, bool skip, EnemyList& enemies, Camera2D& camera);
    bool Active() const { return time >= 0; }
    void Reset() { time = -1; }
    bool Update(float dt, bool skip, Player& player, EnemyList& enemies, Camera2D& camera);
    void Draw(SpriteRenderer& r, const Texture& white, const EnemyResources& assets,
              const Player& player, const Level& level, const Camera2D& camera,
              const Awakening& awakening, float w, float h) const;
private:
    float time = -1, startX = 0, startY = 0, landingX = 0, floorY = 0;
    float tigerX = 0, tigerY = 0, tigerEnd = 0, direction = 1;
    Texture glow, petal;
    bool repeated = false;
    float previousRise = 0, pushX = 0, pushEnd = 0;
    Dialogue thought, mother;
    TextRenderer skipHint;
    Audio* audio = nullptr;
    Audio::SoundId impact, hurt, bell, voice, heartbeat;
};
