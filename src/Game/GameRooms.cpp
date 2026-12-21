#include "Game/Game.h"
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Game/Enemies/EnemyFactory.h"
#include <cstdio>

namespace
{
    constexpr int DoorKey = 'W';
    // 저장 형식 1~2에서 각성 여부를 복구할 때만 사용한다.
    constexpr const char* LegacyFinaleMap = "stage1_painter.txt";
}

bool Game::LoadRoom(const std::string& mapFile, const std::string& doorName, bool restoreShrine)
{
    const std::wstring path = GetExecutableDirectory() + L"assets\\levels\\" +
                              std::wstring(mapFile.begin(), mapFile.end());
    if (!level.Load(device, path, doorName, restoreShrine))
    {
        fprintf(stderr, "[Game] Room load failed: %s\n", mapFile.c_str());
        return false;
    }

    const bool retry = player.IsDead() && currentMap == mapFile;
    shrine.Reset(restoreShrine || (retry && shrine.Lit() && level.Shrine()));
    music.EnterRoom(level.Rules().music);
    bufferedAwakening = false;
    prelude.Reset();
    tigerReversalPlayed = false;
    const bool painter = level.Rules().finale;  // 최종 보스 방 (맵의 room finale 줄)
    if (painter)
        ending.Reset();
    awakening.Reset(player, awakening.Unlocked() || painter, painter ? 100 : awakening.Gauge());
    currentMap = mapFile;
    combo = 0;
    comboTime = 0;
    chain = {};
    entranceDoor = doorName;

    // 쿠나이를 먼저 새로 (지난 방 적에게 박혀 있었을 수 있으니 적을 지우기 전에), 그다음 적을 새로 세운다.
    // 지난 방 적은 다시 들어오면 되살아난다 (아직 방마다 기억하지 않는다).
    kunai = CreateKunai(KunaiKind::Normal, kunaiResources);
    foxKunai.Reset();
    bufferedThrow = bufferedDash = false;
    enemies.clear();
    inEntrance = false;
    introTime = 0.0f;
    // 숲 도착 대화 중에는 중력이 멈추므로 타일과 실제 바닥의 간격을 먼저 없앤다.
    const auto spawnY = [&](float x, float y)
    {
        if (mapFile == StartMap && doorName.empty())
        {
            Level::SolidRect floor;
            for (int dy = 0; dy <= 32; ++dy)
                if (level.FindSolidAt(x, y + dy, floor))
                    return floor.top;
        }
        return y;
    };
    for (const Level::SpawnPoint& spawn : level.GetEnemySpawns())
    {
        auto enemy = EnemyFactory::Create(spawn.kind, enemyResources, enemies);
        enemy->SetLevel(&level);  // 없으면 벽·바닥을 모른다 (중력·충돌이 안 걸림)
        enemy->SetFeetPosition(spawn.x, spawn.kind == EnemyType::Crow ? spawn.y : spawnY(spawn.x, spawn.y));
        if (enemy->IsBoss())
        {
            const auto* west = level.FindDoor("west");
            enemy->SetFeetPosition(spawn.x, west ? west->arriveY : spawn.y);
            inEntrance = true;
        }
        enemies.push_back(std::move(enemy));
    }

    // 주인공: 문으로 왔으면 그 문의 도착 자리, 아니면 맵의 시작 위치
    const Level::Door* door = doorName.empty() ? nullptr : level.FindDoor(doorName);
    if (shrine.Lit())
    {
        player.EnterRoom(level.Shrine()->x, level.Shrine()->y);
    }
    else if (door)
    {
        player.EnterRoom(door->arriveX, door->arriveY);
    }
    else
    {
        player.EnterRoom(level.GetStartX(), spawnY(level.GetStartX(), level.GetStartY()));
    }

    // 호랑이전을 간신히 넘긴 뒤에도 재도전과 같은 체력으로 최종전을 시작한다.
    if (painter)
        player.RestoreHealth();

    // 지난 방의 멈춤·흔들림·슬로모션은 끊고, 카메라는 주인공 위치에 바로 맞춘다.
    if (retry)
        inEntrance = false;
    if (IntroducingPainter())
        painterIntro.Reset();
    hitStopRemaining = 0.0f;
    slowMotionRemaining = 0.0f;
    camera.Snap(player, level, screenWidth, screenHeight);
    return true;
}

int Game::HuntProgress() const
{
    // 맵의 "hunt 이름" 줄이 정한 기록 칸. 처치 목표가 없는 방이면 -1.
    const int* count = record.HuntCount(level.Rules().hunt);
    return count ? *count : -1;
}

bool Game::DoorLocked(const Level::Door& door) const
{
    const int progress = HuntProgress();
    if (door.name == "east" && progress >= 0)
        return progress < RunRecord::Goal;
    return door.requiresClear && !enemies.empty();
}

void Game::TryEnterDoor(const Input& input)
{
    if (fade.Active())
    {
        return;
    }
    const Level::Door* door = level.FindDoorAt(player.GetFeetX(), player.GetFeetY());
    if (!door || DoorLocked(*door))
    {
        return;
    }
    // 맵 끝 출구는 닿기만 하면 넘어간다. 보통 문은 땅에 서서 W(↑)를 눌러야 한다.
    if (!door->automatic &&
        (!player.CanUseDoor() || (!input.WasPressed(DoorKey) && !input.WasPressed(VK_UP))))
    {
        return;
    }
    pendingMap = door->targetMap;
    pendingDoor = door->targetDoor;
    fade.BeginOut(FadeOutTime);
}

void Game::UpdateFade(float deltaTime)
{
    const bool switching = fade.FadingOut();
    if (fade.Update(deltaTime) && switching)
    {
        const bool respawning = player.IsDead();
        if (!LoadRoom(pendingMap, pendingDoor))
            fprintf(stderr, "[Game] Staying in current room after failed transition.\n");
        else if (!respawning)
            SaveGame();
        fade.BeginIn(FadeInTime);
    }
}

bool Game::SaveGame(bool automatic)
{
    SaveData data;
    data.playedSeconds = static_cast<long long>(playTime);

    data.mapName = currentMap;
    data.cleared = cleared;
    data.record = record;
    data.awakened = awakening.Unlocked();
    data.foxGauge = awakening.Active() ? 100 : awakening.Gauge();
    data.entranceDoor = entranceDoor;
    data.shrineActivated = shrine.Lit();
    data.openingWatched = !cutscene.IsPlaying();

    noticeTime = 2.f;
    notice = automatic ? 0 : 1;
    if (saveManager.Save(data))
        return true;
    notice = 2;
    fputs("[Game] Failed to write save.txt\n", stderr);
    return false;
}

bool Game::LoadGame()
{
    SaveData data;
    if (!saveManager.Load(data) || !data.openingWatched)
        return false;

    // 저장 파일로 맵 폴더 밖의 경로나 임의 파일을 열지 않는다.
    const auto& map = data.mapName;
    if (map.size() <= 11 || map.compare(0, 7, "stage1_") != 0 ||
        map.compare(map.size() - 4, 4, ".txt") != 0 ||
        map.substr(7, map.size() - 11).find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos)
        return false;
    if (!LoadRoom(map, data.entranceDoor, data.shrineActivated))
        return false;

    playTime = static_cast<double>(data.playedSeconds);
    cleared = data.cleared;
    record = data.record;
    const bool legacyPainter = data.version < 3 && map == LegacyFinaleMap;
    awakening.Reset(player, data.awakened || legacyPainter, legacyPainter ? 100 : data.foxGauge);
    noticeTime = tutorialTime = 0;
    player.ResetSession();
    stamina.Reset();
    fade.BeginIn(FadeInTime);
    return true;
}
