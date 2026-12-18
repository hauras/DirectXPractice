#pragma once
#include "Game/Effects/FadeEffect.h"
#include "Graphics/Texture.h"
#include "Core/Audio.h"
#include "Game/Cinematics/Dialogue.h"
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <string>

class Input;
class SpriteRenderer;

class Cutscene
{
public:
    struct Slide
    {
        const wchar_t* image;
        const wchar_t* caption = L"";
    };
    bool Play(ID3D11Device* device, const std::wstring& folder,
              std::initializer_list<Slide> slides);
    bool IsPlaying() const { return index < count; }
    void Update(const Input& input, float deltaTime, Audio& audio);
    void SetTypingSound(Audio::SoundId sound) { typingSound = sound; }
    void Draw(SpriteRenderer& renderer, float width, float height) const;

private:
    Audio::SoundId typingSound = Audio::InvalidSound;
    struct Frame
    {
        Texture image;
        Dialogue dialogue;
    };
    std::unique_ptr<Frame[]> frames;
    std::size_t count = 0;
    std::size_t index = 0;

    FadeEffect fade;
    static constexpr float FadeSeconds = .5f;
};
