#include "Game/Cinematics/Dialogue.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <cwchar>
#include <sstream>

bool Dialogue::Prepare(ID3D11Device* device, const std::wstring& content)
{
    text = content;
    visibleCount = 0;
    wordLength = noteIndex = 0;
    typingTimer = 0.0f;
    lineCount = 0;
    if (text.empty())
        return true;
    lines = std::make_unique<TextRenderer[]>(1 + std::count(text.begin(), text.end(), L'\n'));
    std::wistringstream stream(text);
    std::wstring line;
    while (std::getline(stream, line))
    {
        if (!line.empty() && !lines[lineCount].Prepare(device, line))
            return false;
        ++lineCount;
    }
    BYTE pixels[128 * 4]{};
    for (int i = 0; i < 128; ++i)
        pixels[i*4+3] = static_cast<BYTE>(220 * i / 127);
    return gradient.LoadRGBA(device, 1, 128, pixels);
}

void Dialogue::Draw(SpriteRenderer& renderer, float width, float height, float opacity) const
{
    if (!lineCount || opacity <= 0)
        return;
    const float scale = std::min(width / 1280.f, height / 720.f);
    const float step = TextRenderer::Height * scale;
    float y = height - step * (static_cast<float>(lineCount) + 1.f);
    SpriteTint tint;
    tint.opacity = opacity;
    renderer.Draw(gradient, 0, y - 3*step, width, height-y + 3*step, false, {}, 0, tint);
    DrawLines(renderer, width * .5f, y, scale, opacity, true);
}

void Dialogue::DrawLines(SpriteRenderer& renderer, float anchor, float y, float scale,
                         float opacity, bool centered) const
{
    std::size_t start = 0;
    for (std::size_t i = 0; i < lineCount && start < visibleCount; ++i)
    {
        const float x = centered ? anchor - lines[i].Width()*scale*.5f : anchor;
        lines[i].Draw(renderer, x, y, scale, visibleCount-start, opacity);
        const auto end = text.find(L'\n', start);
        if (end == std::wstring::npos)
            break;
        start = end + 1;
        y += TextRenderer::Height * scale;
    }
}

void Dialogue::UpdateWithSound(float deltaTime, Audio& audio, Audio::SoundId sound)
{
    if (!Update(deltaTime))
        return;
    constexpr float pitches[] = {1.f, 1.f, .89f, .89f, .75f, .89f, .75f, .75f};
    const float pitch = pitches[(noteIndex / 2) % std::size(pitches)];
    audio.Play(sound, noteIndex % 2 ? .215f : .32f, pitch, .005f);
}

bool Dialogue::Update(float deltaTime)
{
    if (IsFinished()) return false;

    bool playTick = false;
    typingTimer += deltaTime;

    while (typingTimer >= typingInterval && !IsFinished())
    {
        typingTimer -= typingInterval;
        const wchar_t ch = text[visibleCount++];
        if (!std::wcschr(L" \r\n\t.,!?…「」", ch))
        {
            noteIndex = wordLength++;
            playTick = true;
        }
        else
            wordLength = 0;
    }
    return playTick;
}

bool Dialogue::IsFinished() const
{
    return visibleCount >= text.size();
}
