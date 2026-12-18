#pragma once
#include "Game/Enemies/Enemy.h"
#include "Game/World/Level.h"
#include <string>

class Audio;

class GameMusic
{
public:
    void Initialize(Audio& audio);
    void EnterRoom(Level::Music room);
    void FadeToSilence(float dt);
    void Update(float dt, bool opening, bool dialogue, bool rising,
                const EnemyList& enemies, float x, float y, bool awakened = false);

private:
    enum class Song { Opening, Forest, Fortress, Tiger, Battle, Awakening, Painter, None };
    static constexpr const wchar_t* files[] = {
        L"opening_fox_seal.wav", L"plum_forest_moon.wav", L"fortress_silent_halls.wav",
        L"tiger_ink_fury.wav", L"fortress_ink_chase.wav", L"nine_tails.wav", L"painter_final.wav"
    };
    Audio* audio = nullptr;
    Song current = Song::None;
    Song roomSong = Song::Forest;
    float retryTime = 0.f;
    float volume = 0;
    float combatTime = 0;
    bool wasTalking = false;
};
