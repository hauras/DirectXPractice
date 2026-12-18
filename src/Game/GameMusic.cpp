#include "Game/GameMusic.h"
#include "Core/Audio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

void GameMusic::Initialize(Audio& output)
{
    audio = &output;
    for (const auto* file : files)
        if (!audio->PreloadMusic(file))
            fprintf(stderr, "[Music] Could not preload %ls\n", file);
}

void GameMusic::EnterRoom(Level::Music room)
{
    // 곡은 맵 파일의 music 줄이 정한다.
    combatTime = 0;
    switch (room)
    {
    case Level::Music::Forest:   roomSong = Song::Forest;   break;
    case Level::Music::Tiger:    roomSong = Song::Tiger;    break;
    case Level::Music::Painter:  roomSong = Song::Painter;  break;
    case Level::Music::Fortress: roomSong = Song::Fortress; break;
    }
}

void GameMusic::FadeToSilence(float dt)
{
    volume = std::max(0.f,volume-dt*1.2f);
    audio->SetMusicVolume(volume);
    if (volume==0) current = Song::None;
}

void GameMusic::Update(float dt, bool opening, bool dialogue, bool rising,
                       const EnemyList& enemies, float x, float y, bool awakened)
{
    Song target = roomSong;
    float level = .27f;
    if (opening)
    {
        target = Song::Opening;
        level = .24f;
    }
    else if (dialogue)
    {
        target = Song::Forest;
        level = rising ? .055f : .16f;
    }
    else if (roomSong == Song::Tiger || roomSong == Song::Painter)
    {
        const bool bossAlive = std::any_of(enemies.begin(), enemies.end(),
            [](const auto& enemy) { return enemy->IsBoss() && !enemy->IsDead(); });
        if (!bossAlive)
            target = Song::Fortress;
    }
    else
    {
        // 첫 대화 직후에는 바로 전투로 진입한다. 잠시 거리가 벌어져도 곡을 유지한다.
        combatTime = wasTalking ? 4.f : std::max(0.f, combatTime - dt);
        bool alive = false;
        for (const auto& enemy : enemies)
        {
            if (enemy->IsDead())
                continue;
            alive = true;
            const float dx = std::abs(enemy->GetFeetX() - x);
            const float dy = std::abs(enemy->GetFeetY() - y);
            if ((dx < 340 && dy < 145) || (enemy->IsAttacking() && dx < 850 && dy < 400))
                combatTime = std::max(combatTime, 3.f);
        }
        if (!alive)
            combatTime = 0;
        if (combatTime > 0)
            target = Song::Battle;
    }
    if (awakened)
    {
        target = Song::Awakening;
        level = .38f;
    }
    wasTalking = dialogue;
    if (target == Song::Tiger || target == Song::Battle || target == Song::Painter)
        level = .36f;

    // 현재 곡을 먼저 낮추고 무음에서 교체한다. 방만 바뀌면 같은 곡을 이어 간다.
    retryTime = std::max(0.f, retryTime - dt);
    if (target != current && retryTime == 0.f)
    {
        volume = std::max(0.f, volume - dt * .85f);
        audio->SetMusicVolume(volume);
        if (volume > 0)
            return;
        if (!audio->LoadMusic(files[static_cast<int>(target)]))
        {
            fprintf(stderr, "[Music] Could not start track\n");
            retryTime = 3.f;
            return;
        }
        current = target;
    }
    volume += std::max(-.65f * dt, std::min(level - volume, .48f * dt));
    audio->SetMusicVolume(volume);
}
