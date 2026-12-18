#pragma once
#include "Game/Cinematics/Dialogue.h"
#include <array>

class Input;
class Enemy;

class ForestDialogue
{
public:
    bool Prepare(ID3D11Device* device, Audio& audio, Audio::SoundId sound);
    void DrawEnemy(SpriteRenderer& renderer, const Enemy& enemy) const;
    bool IsPlaying() const { return index < pages.size(); }
    bool IsRising() const { return rising; }
    void Update(const Input& input, float deltaTime, Audio& audio);
    void Draw(SpriteRenderer& renderer, const Texture& white, float width, float height) const;

private:
    struct Page
    {
        Texture portrait;
        Dialogue line;
    };
    std::array<Page, 3> pages;
    std::size_t index = pages.size();
    Audio::SoundId typingSound = Audio::InvalidSound;
    TextRenderer name, reveal, advance, finish;
    Texture panel;
    Texture riseSheet;
    Audio::SoundId spawnSound = Audio::InvalidSound;
    bool rising = false;
    float riseTime = 0.f;
};
