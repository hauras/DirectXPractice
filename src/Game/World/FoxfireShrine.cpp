#include "Game/World/FoxfireShrine.h"
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <cmath>

bool FoxfireShrine::Initialize(ID3D11Device* device, Audio& sound)
{
    audio = &sound;
    bell = sound.Load(L"foxfire_bell.wav");
    const auto folder = GetExecutableDirectory() + L"assets\\sprites\\";
    return inactive.Load(device, folder + L"foxfire_shrine_inactive.png") &&
           ignite.Load(device, folder + L"foxfire_shrine_ignite.png") &&
           idle.Load(device, folder + L"foxfire_shrine_idle.png") &&
           petal.Load(device, folder + L"petal.png");
}

void FoxfireShrine::Reset(bool alreadyLit)
{
    lit = alreadyLit;
    time = lit ? 1.4f : 0.f;
}

bool FoxfireShrine::Update(float dt, float dx, float dy)
{
    if (lit)
    {
        time += dt;
        if (time >= 1.8f)
            time = 1.4f + std::fmod(time - 1.4f, 0.4f);
        return false;
    }
    if (std::abs(dx) > 70.f || dy < -100.f || dy > 16.f)
        return false;
    lit = true;
    audio->Play(bell, 0.52f);
    return true;
}

void FoxfireShrine::Draw(SpriteRenderer& renderer, float x, float y) const
{
    const bool lighting = lit && time < 0.6f;
    const int count = !lit ? 1 : lighting ? 6 : 4;
    const int frame = static_cast<int>((lighting || !lit ? time : time - 0.6f) * 10.f) % count;
    const float width = 1.f / count;
    renderer.Draw(!lit ? inactive : lighting ? ignite : idle, x - 42, y - 112, 84, 112,
                  false, {frame * width, 0, width, 1});
    if (!lit || time >= 1.4f)
        return;
    for (int i = 0; i < 18; ++i)
    {
        const float t = time - 0.18f - (i % 6) * 0.04f;
        if (t < 0 || t >= 1.f)
            continue;
        const float angle = i * 2.4f;
        const float px = x + std::cos(angle) * 90 * t + 9 * std::sin(7 * t + angle);
        const float py = y - 52 - (155 + 54 * std::sin(angle)) * t + 157 * t * t;
        SpriteTint tint;
        tint.opacity = std::min(1.f, (1.f - t) * 3);
        renderer.Draw(petal, px - 5, py - 5, 10, 10, false, {(i % 4) * 0.25f, 0, 0.25f, 1},
                      angle + 5 * t, tint);
    }
}
