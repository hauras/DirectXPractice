#include "Game/Enemies/Boss/BossBase.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>

void BossBase::Pose(SpriteRenderer& renderer, const Texture& sheet, float t, float x,
                    float scale, bool flip, float alpha) const
{
    const float cell = static_cast<float>(sheet.GetHeight());
    const float size = cell * scale;
    SpriteTint tint;
    tint.opacity = std::min(1.0f, std::max(0.0f, alpha));
    renderer.Draw(sheet, x - size * 0.5f, feetY - (cell - 16) * scale,
                  size, size, flip, Frame(t), 0, tint);
}

void BossBase::DrawEntrance(SpriteRenderer& renderer, float time) const
{
    renderer.SetSmooth(true);
    // 포효와 봉인 파열 순간에 퍼지는 빛.
    const float pulse = time - pulseTime;
    if (pulse >= 0 && pulse < 0.58f)
    {
        const float u = pulse / 0.58f;
        const float size = 60 + 390 * u;
        const SpriteTint glow{0.72f, 0.35f, 1, 1, 0.85f * (1 - u)};
        renderer.SetAdditive(true);
        renderer.Draw(resources.ringTexture, feetX - size / 2, feetY - 82 - size / 2, size, size,
                      false, {}, 0, glow);
        renderer.SetAdditive(false);
    }
    DrawSequence(renderer, time);
    renderer.SetSmooth(false);
}
