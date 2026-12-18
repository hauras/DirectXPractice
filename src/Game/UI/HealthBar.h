#pragma once
#include "Graphics/Texture.h"

class SpriteRenderer;

class HealthBar
{
public:
    bool Initialize(ID3D11Device* device);
    void Draw(SpriteRenderer* sprintRenderer, float healthRatio) const;
private:

    Texture frameTexture;
    Texture whiteTexture;
};
