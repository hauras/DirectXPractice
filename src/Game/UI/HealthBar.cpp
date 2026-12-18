#include "Game/UI/HealthBar.h"
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <math.h>
bool HealthBar::Initialize(ID3D11Device* device)
{
    const std::wstring folder = GetExecutableDirectory() + L"assets\\sprites\\";

    return frameTexture.Load(device, folder + L"health_bar_frame.png") &&
           whiteTexture.Load(device, folder + L"ui_white.png");
}

void HealthBar::Draw(SpriteRenderer* sprintRenderer, float healthRatio) const
{
    const float barX = 24.0f;
    const float barY = 20.0f;

    const float slotX = barX + 52.0f;
    const float slotY = barY + 15.0f;

    const float slotWidth = 415.0f;
    const float slotHeight = 20.0f;

    const float ratio = std::max(0.0f, std::min(1.0f, healthRatio));
    const float fillWidth = slotWidth * ratio;

    SpriteTint background{0.12f, 0.04f, 0.09f, 1.0f, 1.0f};
    SpriteTint red{0.82f, 0.12f, 0.22f, 1.0f, 1.0f};
    SpriteTint shine{1.0f, 0.45f, 0.48f, 1.0f, 0.8f};

    sprintRenderer->Draw(whiteTexture, slotX, slotY,
    slotWidth, slotHeight, false, {}, 0.0f, background);

    if (fillWidth > 0.0f)
    {
        sprintRenderer->Draw(whiteTexture, slotX, slotY,
            fillWidth, slotHeight, false, {}, 0.0f, red);

        sprintRenderer->Draw(whiteTexture, slotX, slotY + 2.0f,
            fillWidth, 4.0f, false, {}, 0.0f, shine);
    }

    sprintRenderer->Draw(frameTexture, barX, barY, 500.0f, 50.0f);
}
