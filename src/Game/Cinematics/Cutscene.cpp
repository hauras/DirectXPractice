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
    darkness = 1.0f;
    fadeState = FadeState::FadeIn;
    return true;
}

void Cutscene::Update(const Input& input, float deltaTime, Audio& audio)
{
    if (!IsPlaying())
        return;

    switch (fadeState)
    {
    case FadeState::FadeIn:
        darkness -= fadeSpeed * deltaTime;

        if (darkness <= 0.0f)
        {
            darkness = 0.0f;
            fadeState = FadeState::Showing;
        }
        break;

    case FadeState::Showing:
        frames[index].dialogue.UpdateWithSound(deltaTime, audio, typingSound);
        
        // 첫 Space는 남은 글자를 한 번에 보여 주고, 다 나온 뒤의 Space가 다음 장면으로 넘긴다.
        if (input.WasPressed(VK_SPACE))
        {
            if (!frames[index].dialogue.IsFinished())
                frames[index].dialogue.RevealAll();
            else
                fadeState = FadeState::FadeOut;
        }
        break;

    case FadeState::FadeOut:
        darkness += fadeSpeed * deltaTime;

        if (darkness >= 1.0f)
        {
            darkness = 1.0f;
            ++index;
            fadeState = FadeState::FadeIn;
        }
        break;
    }
}

void Cutscene::Draw(SpriteRenderer& renderer, float width, float height) const
{
    if (!IsPlaying())
        return;

    renderer.SetCameraOffset(0.0f, 0.0f);
    SpriteTint black;
    black.r = 0.0f;
    black.g = 0.0f;
    black.b = 0.0f;
    black.fill = darkness;

    renderer.Draw(frames[index].image, 0, 0, width, height, false, {}, 0.0f, black);
    frames[index].dialogue.Draw(renderer, width, height, 1.0f - darkness);
}
