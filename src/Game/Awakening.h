#pragma once
#include "Game/Enemies/Enemy.h"
#include "Graphics/TextRenderer.h"

class Player;
class Level;
class PlumBurst;

class Awakening
{
public:
    bool Initialize(ID3D11Device* device, Audio& audio);
    void Reset(Player& player, bool learned, int charge);
    bool Active() const { return remaining > 0 || strikes > 0; }
    bool Unlocked() const { return unlocked; }
    int Gauge() const { return gauge; }
    bool Presenting() const { return intro > 0; }
    bool Remembering() const { return intro > IntroDuration; }
    bool Rising() const { return intro > 0 && intro <= RiseDuration; }
    float RiseProgress() const { return Rising() ? 1.f-intro/RiseDuration : 0.f; }
    void AdvanceIntro(float dt, bool skip);
    void Activate(Player& player, bool first, bool shortIntro = false);
    // 마지막 일격이 끝난 프레임에 true.
    bool Update(float dt, bool pressed, Player& player, EnemyList& enemies, const Level& level, PlumBurst& burst);
    void Charge(int amount);
    void DrawTails(SpriteRenderer& r, const Texture& white, const Player& player) const;
    void DrawStar(SpriteRenderer& r, const Texture& white) const;
    void DrawUI(SpriteRenderer& r, const Texture& white, float w, float h) const;

private:
    static constexpr float Duration = 8.f;
    static constexpr float RiseDuration = 2.2f;
    static constexpr float IntroDuration = 3.f + RiseDuration;
    static constexpr float LineDuration = 3.4f;
    static constexpr int LineCount = 3;
    static constexpr float MemoryDuration = LineDuration * LineCount;
    bool unlocked = false;
    int gauge = 0;
    float remaining = 0, intro = 0, elapsed = 0;
    float centerX = 0, centerY = 0, strikeTime = 0;
    int strikes = 0;
    Texture portrait, memory;
    TextRenderer lines[LineCount], skipHint;
    TextRenderer title, vow, hint, ready, release, building;
    Audio* audio = nullptr;
    int chime = -1, slash = -1;
};
