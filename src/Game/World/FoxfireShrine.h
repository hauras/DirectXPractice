#pragma once
#include "Core/Audio.h"
#include "Graphics/Texture.h"

class SpriteRenderer;

class FoxfireShrine
{
public:
    bool Initialize(ID3D11Device* device, Audio& audio);
    void Reset(bool lit);
    bool Update(float dt, float dx, float dy);
    void Draw(SpriteRenderer& renderer, float x, float y) const;
    bool Lit() const { return lit; }

private:
    Texture inactive, ignite, idle, petal;
    Audio* audio = nullptr;
    Audio::SoundId bell = Audio::InvalidSound;
    bool lit = false;
    float time = 0;
};
