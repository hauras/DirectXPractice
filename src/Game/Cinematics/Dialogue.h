#pragma once
#include "Graphics/TextRenderer.h"
#include "Core/Audio.h"
#include <memory>

class Dialogue
{
public:
    bool Prepare(ID3D11Device* device, const std::wstring& content);
    void Draw(SpriteRenderer& renderer, float width, float height, float opacity) const;
    void DrawLines(SpriteRenderer& renderer, float x, float y, float scale,
                   float opacity, bool centered) const;
    void RevealAll() { visibleCount = text.size(); }
    // 글자 텍스처는 그대로 두고 한 글자씩 나오기만 처음부터 다시 한다.
    void Restart() { visibleCount = wordLength = noteIndex = 0; typingTimer = 0.0f; }
    void UpdateWithSound(float deltaTime, Audio& audio, Audio::SoundId sound);

    // 이번 프레임에 소리를 낼 글자가 나타났는지 반환한다.
    bool Update(float deltaTime);
    std::size_t NoteIndex() const { return noteIndex; }
    bool IsFinished() const;
    bool Started() const { return visibleCount > 0; }
private:
    std::wstring text;
    std::size_t visibleCount = 0;
    std::size_t wordLength = 0;
    std::size_t noteIndex = 0;
    float typingTimer = 0.0f;
    float typingInterval = 0.06f;
    
    std::unique_ptr<TextRenderer[]> lines;
    std::size_t lineCount = 0;
    Texture gradient;
};
