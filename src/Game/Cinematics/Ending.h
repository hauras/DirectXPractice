#pragma once
#include "Game/Cinematics/Dialogue.h"
#include "Game/Save/SaveData.h"

class Ending
{
public:
    // 그림·글자·소리는 게임을 켤 때 한 번만 불러 둔다. 화공 방에 들어올 때는 Reset만 부른다.
    bool Prepare(ID3D11Device* device, Audio& audio);
    void Reset() { stage = Stage::Off; time = 0; vow.Restart(); farewell.Restart(); }
    void Begin(Audio& audio, ID3D11Device* device, const RunRecord& record, long long seconds);
    bool Active() const { return stage != Stage::Off; }
    bool Dissolving() const { return stage == Stage::LastHit; }
    bool Update(float dt, bool advance, Audio& audio);
    void Draw(SpriteRenderer& r, const Texture& white, const Texture& ring, float w, float h) const;

private:
    enum class Stage { Off, LastHit, Seal, Dawn, Results, Credits };
    Stage stage = Stage::Off;
    float time = 0;
    Texture seal, dawn;
    Dialogue vow, farewell;
    TextRenderer credits[5], next;
    TextRenderer heading, labels[4], values[4], proceed;
    bool resultsReady = false;
    void DrawResults(SpriteRenderer& r, const Texture& white, float w, float h) const;
    Audio::SoundId impact, bell, fire, typing;
};
