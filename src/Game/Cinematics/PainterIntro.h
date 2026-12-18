#pragma once
#include "Game/Cinematics/Dialogue.h"

class PainterIntro
{
public:
    // 대사·소리는 게임을 켤 때 한 번만 불러 둔다. 등장 연출을 다시 볼 때는 Reset만 부른다.
    bool Prepare(ID3D11Device* device, Audio& audio);
    void Reset();
    // 벼루와 화공이 나타나는 동작은 대사를 읽는 동안 멈춘다.
    bool Update(float dt, bool advance, Audio& audio, float& poseTime);
    float Zoom() const;
    void Draw(SpriteRenderer& r, const Texture& stroke, float w, float h) const;

private:
    static constexpr int Count = 7;
    Dialogue lines[Count];
    TextRenderer painter, hero, title, hint;
    Audio::SoundId typing, rise, slash, seal;
    int line = 0;
    float hold = 0, titleTime = 0, elapsed = 0;
};
