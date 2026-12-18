#include "Game/Cinematics/Cutscene.h"
#include "Core/Input.h"
#include "Graphics/SpriteRenderer.h"
#include <cstdio>
#include <utility>

bool Cutscene::Play(ID3D11Device* device, const std::wstring& folder,
                    std::initializer_list<Slide> slides)
{
    auto loaded = std::make_unique<Frame[]>(slides.size());
    std::size_t i = 0;
    for (const auto& slide : slides)
    {
        const auto path = folder + slide.image;
        if (!loaded[i].image.Load(device, path) ||
            !loaded[i].dialogue.Prepare(device, slide.caption))
        {
            fprintf(stderr, "[Cutscene] Failed to load %ls\n", path.c_str());
            return false;
        }
        ++i;
    }

    frames = std::move(loaded);
    count = slides.size();
    index = 0;
    fade.BeginIn(FadeSeconds);
    return true;
}

void Cutscene::Update(const Input& input, float deltaTime, Audio& audio)
{
    if (!IsPlaying())
        return;

    if (fade.Active())
    {
        const bool next = fade.FadingOut();
        if (fade.Update(deltaTime) && next)
        {
            ++index;
            if (IsPlaying())
                fade.BeginIn(FadeSeconds);
        }
        return;
    }
    auto& dialogue = frames[index].dialogue;
    if (input.WasPressed(VK_SPACE))
    {
        if (dialogue.IsFinished())
            fade.BeginOut(FadeSeconds);
        else
            dialogue.RevealAll();
    }
    else
        dialogue.UpdateWithSound(deltaTime, audio, typingSound);
}

void Cutscene::Draw(SpriteRenderer& renderer, float width, float height) const
{
    if (!IsPlaying())
        return;

    renderer.SetCameraOffset(0.0f, 0.0f);
    const float darkness = fade.Darkness();
    SpriteTint black;
    black.r = 0.0f;
    black.g = 0.0f;
    black.b = 0.0f;
    black.fill = darkness;

    renderer.Draw(frames[index].image, 0, 0, width, height, false, {}, 0.0f, black);
    frames[index].dialogue.Draw(renderer, width, height, 1.0f - darkness);
}
