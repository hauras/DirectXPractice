#include "Game/Game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Audio.h"
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Game/Combat.h"
#include "Game/Enemies/EnemyFactory.h"
#include "Game/Enemies/Boss/InkPainter.h"
#include "Game/Enemies/Boss/BossBase.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    // 돌진이 도착한 순간의 손맛: 게임을 아주 잠깐 멈추고(히트스톱) 화면을 흔든다.
    constexpr float HitStopTime = 0.05f;
    // 완벽 회피 슬로모션: 이 시간(실제 시간) 동안 게임이 이 비율로 느리게 흐른다.
    constexpr float SlowMotionTime = 0.3f;
    constexpr float SlowMotionScale = 0.3f;

    // 방 바꾸기
    constexpr const char* StartMap = "stage1_room_a.txt";
    // 저장 형식 1~2에는 각성 기록이 없어서, 이 방에서 저장했으면 각성한 것으로 본다.
    constexpr const char* LegacyFinaleMap = "stage1_painter.txt";
    constexpr int DoorKey = 'W';         // 문 안에서 누르면 들어간다 (↑도 됨)
    constexpr float FadeOutTime = 0.2f;  // 검게 덮이는 시간 (그동안 게임은 멈춤)
    constexpr float FadeInTime = 0.25f;  // 새 방에서 밝아지는 시간

}

bool Game::Initialize(ID3D11Device* newDevice, Audio& audio, float newScreenWidth, float newScreenHeight)
{
    device = newDevice;
    screenWidth = newScreenWidth;
    screenHeight = newScreenHeight;

    if (!player.Initialize(device, audio))
    {
        fputs("[Game] Player initialization failed.\n", stderr);
        return false;
    }
    player.SetLevel(&level);

    // 적 그림·소리는 한 번만 불러 둔다. 적은 방을 불러올 때 맵의 'E' 자리마다 만든다.
    if (!enemyResources.Load(device, audio))
    {
        fputs("[Game] Enemy initialization failed.\n", stderr);
        return false;
    }

    if (!kunaiResources.Load(device) || !plumBurst.Initialize(device) || !stamina.Initialize(device) ||
        !hud.Initialize(device) || !shrine.Initialize(device, audio) ||
        !fadeTexture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\ui_white.png"))
    {
        fputs("[Game] Kunai / plum burst / stamina bar initialization failed.\n", stderr);
        return false;
    }

    const wchar_t* hints[] = {L"허공의 벼루를 쿠나이로 두 번 맞혀라", L"벼루에 금이 갔다. 한 번 더!",
                              L"만물귀묵  ·  매화에 쿠나이를 던지고 R로 올라가라",
                              L"벼루가 드러났다!  쿠나이로 봉인을 깨라", L"벼루 파괴  ·  지금 공격하라"};
    for (int i=0; i<5; ++i)
        if (!painterHints[i].Prepare(device,hints[i])) return false;

    gameAudio = &audio;
    stickSound = audio.Load(L"kunai_stick.wav");
    inkStickSound = audio.Load(L"kunai_ink.wav");
    blinkSound = audio.Load(L"kunai_blink.wav");
    music.Initialize(audio);

    // 엔딩·화공 등장의 그림·소리는 여기서 한 번만 불러 둔다. (방마다 부르면 소리가 계속 쌓인다)
    return awakening.Initialize(device, audio) && menu.Initialize(device, audio) &&
           ending.Prepare(device, audio) && painterIntro.Prepare(device, audio);
}

bool Game::StartNewGame()
{
    playTime = 0;
    record = {};
    cleared = false;
    awakening.Reset(player, false, 0);
    Audio& audio = *gameAudio;
    if (!cutscene.Play(device, GetExecutableDirectory() + L"assets\\cutscenes\\opening\\", {
        {L"01-legend.png", L"오래전, 한 화공의 원한이 먹에 깃들었다.\n그의 붓끝에서 태어난 것들은 산을 집어삼켰다."},
        {L"02-seal.png", L"아홉 꼬리를 가진 여우가 자신의 힘을 나누어\n저주받은 먹을 봉인했다."},
        {L"03-village.png", L"그리고 오랜 세월이 흘렀다.\n사람들은 그날의 재앙을 잊어갔다."},
        {L"04-bead-v3.png", L"「……어째서 구슬의 빛이……?」"},
        {L"05-rupture.png", L"「설마…… 봉인이 깨진 건가?」"}
    }))
        return false;

    const auto typingSound = audio.Load(L"dialogue_string.wav");
    cutscene.SetTypingSound(typingSound);
    if (!forestDialogue.Prepare(device, audio, typingSound))
        return false;

    // 1스테이지 방 A: 매화 숲 + 바깥 성문. 성문으로 방 B(산성 안)에 간다.
    return LoadRoom(StartMap, "");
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
    const bool painter = level.Rules().finale;  // 최종 보스 방 (맵의 room finale 줄)
    if (painter)
        ending.Reset();
    awakening.Reset(player, awakening.Unlocked() || painter, painter ? 100 : awakening.Gauge());
    currentMap = mapFile;
    combo = 0;
    comboTime = 0;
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

void Game::RecordCombat(float dt, bool tookDamage)
{
    comboTime = std::max(0.f,comboTime-dt);
    if (comboTime <= 0) combo = 0;
    const int before = HuntProgress();
    for (auto& enemy : enemies)
    {
        bool killed;
        const int hits = enemy->ConsumePlayerHits(killed);
        if (!hits) continue;
        combo += hits;
        comboTime = 2.f;
        record.bestCombo = std::max(record.bestCombo,combo);
        if (!killed) continue;
        ++record.kills;
        if (int* count = record.HuntCount(level.Rules().hunt))
            *count = std::min(RunRecord::Goal, *count + 1);
    }
    if (tookDamage) combo = 0;
    if (player.IsDead()) ++record.deaths;
    if (before >= 0 && before < RunRecord::Goal && HuntProgress() == RunRecord::Goal)
        gameAudio->Play(inkStickSound,.8f,1.5f);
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

void Game::UpdatePause(const Input& input, float dt)
{
    const auto action = menu.Update(input, dt);
    if (action == MainMenu::Action::Resume)
        paused = false;
    else if (action == MainMenu::Action::Restart)
    {
        if (!LoadRoom(currentMap, entranceDoor, shrine.Lit()))
        {
            menu.ShowError();
            return;
        }
        player.RestoreHealth();
        inEntrance = false;
        fade.BeginIn(FadeInTime);
        paused = false;
    }
    else if (action == MainMenu::Action::Home)
    {
        if (!SaveGame())
        {
            menu.ShowError();
            return;
        }
        menu.ReturnHome();
        paused = false;
        inMenu = true;
        noticeTime = tutorialTime = 0;
        player.ResetSession();
        stamina.Reset();
        plumBurst.Update(5.f);
    }
}

void Game::Update(const Input& input, float deltaTime, float newScreenWidth, float newScreenHeight)
{
    screenWidth = newScreenWidth;
    screenHeight = newScreenHeight;
    camera.SetShakeEnabled(menu.ShakeEnabled());
    if (inMenu)
    {
        music.Update(deltaTime, true, false, false, enemies, 0, 0);
        const auto action = menu.Update(input, deltaTime);
        if (action == MainMenu::Action::Quit)
            PostQuitMessage(0);
        else if (action == MainMenu::Action::Continue || action == MainMenu::Action::NewGame)
        {
            saveManager.SelectSlot(menu.Slot());
            const bool started = action == MainMenu::Action::Continue ? LoadGame() : StartNewGame();
            if (started)
                inMenu = false;
            else
                menu.ShowError();
        }
        return;
    }
    if (ending.Active())
    {
        if (ending.Dissolving())
        {
            music.FadeToSilence(deltaTime);
            camera.UpdateShake(deltaTime);
            plumBurst.Update(deltaTime*.45f);
            for (auto& e : enemies)
                if (e->IsBoss() && !e->IsGone())
                    e->Update(deltaTime*.32f,player.GetFeetX(),player.GetFeetY());
        }
        else music.Update(deltaTime,true,false,false,enemies,0,0);
        if (ending.Update(deltaTime,input.WasPressed(VK_SPACE),*gameAudio))
        {
            if (!clearSaved) clearSaved = SaveGame();
            menu.ReturnHome();
            if (!clearSaved) menu.ShowError();
            inMenu = true;
            player.ResetSession();
            stamina.Reset();
            plumBurst.Update(5.f);
            noticeTime = tutorialTime = 0;
        }
        return;
    }
    if (paused)
    {
        UpdatePause(input,deltaTime);
        return;
    }
    if (input.WasPressed(VK_ESCAPE) && !cutscene.IsPlaying() && !forestDialogue.IsPlaying() &&
        !player.IsDead() && !fade.Active())
    {
        menu.Pause(!inEntrance);
        paused = true;
        return;
    }
    noticeTime = std::max(0.f,noticeTime-deltaTime);
    if (!cutscene.IsPlaying() && !forestDialogue.IsPlaying() && !player.IsDead() && !fade.Active() && !inEntrance)
    {
        playTime += deltaTime;
        tutorialTime = std::max(0.f,tutorialTime-deltaTime);
    }
    if (IntroducingPainter())
        music.FadeToSilence(deltaTime);
    else
        music.Update(deltaTime, cutscene.IsPlaying() || awakening.Remembering(), forestDialogue.IsPlaying(),
                 forestDialogue.IsRising(), enemies, player.GetFeetX(), player.GetFeetY(),
                 awakening.Active() && !awakening.Remembering());
    if (awakening.Presenting())
    {
        awakening.AdvanceIntro(deltaTime, input.WasPressed(VK_SPACE));
        return;
    }

    if (cutscene.IsPlaying())
    {
        cutscene.Update(input, deltaTime, *gameAudio);
        if (!cutscene.IsPlaying())
        {
            fade.BeginIn(FadeInTime);
        }
        return;
    }
    if (forestDialogue.IsPlaying())
    {
        if (fade.Active())
            UpdateFade(deltaTime);
        else
        {
            forestDialogue.Update(input, deltaTime, *gameAudio);
            if (!forestDialogue.IsPlaying())
            {
                tutorialTime = 28.f;
                SaveGame();
            }
        }
        return;
    }
    
    if (!fade.Active() && !player.IsDead() && !inEntrance)
    {
        if (input.WasPressed(VK_F9))
        {
            const double elapsed = playTime;
            if (LoadGame())
            {
                playTime = std::max(playTime, elapsed);
                return;
            }
        }
        if (input.WasPressed(VK_F5))
            SaveGame(false);
    }
    if (input.WasPressed(VK_F1))
    {
        level.SetShowTiles(!level.IsShowingTiles());
    }

    if (inEntrance)
    {
        UpdateFade(deltaTime);
        if (!fade.Active())
        {
            if (IntroducingPainter())
            {
                const float previous = introTime;
                if (input.WasPressed(VK_SPACE) ||
                    painterIntro.Update(deltaTime,input.WasPressed(VK_RETURN),*gameAudio,introTime))
                    inEntrance = false;
                if (previous < 2.95f && introTime >= 2.95f)
                {
                    gameAudio->Play(enemyResources.guardBreakSound,.8f,.65f);
                    camera.Shake(.16f);
                }
                camera.UpdateShake(deltaTime);
                return;
            }
            const float oldTime = introTime;
            introTime += deltaTime;
            if ((oldTime < 1.1f && introTime >= 1.1f) || (oldTime < 2.95f && introTime >= 2.95f))
            {
                enemyResources.audio->Play(enemyResources.guardBreakSound, 0.8f, oldTime < 1.1f ? 0.9f : 0.65f);
                camera.Shake(.16f);
            }
            if (input.WasPressed(VK_SPACE) || introTime >= BossBase::EntranceTime)
                inEntrance = false;
        }
        camera.UpdateShake(deltaTime);
        return;
    }
    if (!fade.Active() && !player.IsDead() && input.WasPressed('Q'))
        bufferedAwakening = true;
    if (fade.FadingOut())
    {
        // 방을 떠나는 중: 게임을 멈추고 화면만 어두워진다.
    }
    else if (hitStopRemaining > 0.0f)
    {
        // 멈춘 동안에도 카메라는 움직이므로 클릭한 월드 좌표를 보관한다.
        if (input.WasRightClicked())
        {
            bufferedThrow = true;
            bufferedAimX = input.GetMouseX() + camera.X();
            bufferedAimY = input.GetMouseY() + camera.Y();
        }
        bufferedDash |= input.WasPressed('R');
        if (input.WasLeftClicked())
            player.BufferDashAttack();
        // 멈칫하는 동안은 게임 시간을 흘리지 않는다. 화면은 그대로 그린다.
        hitStopRemaining -= deltaTime;
    }
    else
    {
        // 슬로모션 중에는 게임 시간을 느리게 흘린다. 남은 시간은 실제 시간으로 줄인다.
        float worldDelta = deltaTime;
        if (slowMotionRemaining > 0.0f)
        {
            slowMotionRemaining -= deltaTime;
            worldDelta *= SlowMotionScale;
        }
        if (bufferedThrow || bufferedDash)
        {
            Input resumed = input;
            if (bufferedThrow && !input.WasRightClicked())
            {
                resumed.OnMouseMove(bufferedAimX - camera.X(), bufferedAimY - camera.Y());
                resumed.OnRightButtonDown();
            }
            if (bufferedDash)
            {
                resumed.OnKeyUp('R');
                resumed.OnKeyDown('R');
            }
            bufferedThrow = bufferedDash = false;
            UpdateWorld(resumed, worldDelta);
        }
        else
            UpdateWorld(input, worldDelta);
    }

    if (ending.Active()) return;
    // 문은 멈칫(히트스톱) 중에도 본다. 누른 순간이 멈칫 프레임이면 입력을 놓치기 때문.
    if (!player.IsDead())
        TryEnterDoor(input);
    else if (awakening.Active())
        awakening.Reset(player, true, 0);
    else if (player.DeathFinished() && !fade.Active())
    {
        pendingMap = currentMap;
        pendingDoor = entranceDoor;
        fade.BeginOut(FadeOutTime);
    }
    UpdateFade(deltaTime);
    camera.UpdateShake(deltaTime);
    camera.Follow(deltaTime, player, level, screenWidth, screenHeight);

    // UI는 멈춤·슬로모션과 상관없이 실제 시간으로 움직인다.
    hud.Update(deltaTime, player.GetSelectedKunai(), stamina.GetValue());
}

void Game::UpdateWorld(const Input& input, float deltaTime)
{
    if (!player.IsDead() && awakening.Update(deltaTime, bufferedAwakening, player, enemies, level, plumBurst))
        camera.Shake(.15f);
    bufferedAwakening = false;
    player.SetCamera(camera.X(), camera.Y());
    level.UpdatePendulums(deltaTime);
    player.Update(input, deltaTime, *kunai, stamina);
    if (player.IsDead())
        return;
    if (const auto* point = level.Shrine())
    {
        if (shrine.Update(deltaTime, player.GetFeetX() - point->x, player.GetFeetY() - point->y))
        {
            player.RestoreHealth();
            SaveGame();
        }
    }
    const auto* hazard = level.FindHazardAt(player.GetFeetX(), player.GetFeetY());
    if (!hazard)
        hazard = level.HitPendulum(player.GetFeetX(), player.GetFeetY(),
                                    player.GetBodyHalfWidth(), player.GetBodyHeight());
    if (hazard)
    {
        player.EnterRoom(hazard->safeX, hazard->safeY);
        kunai = CreateKunai(KunaiKind::Normal, kunaiResources);
        foxKunai.Reset();
        camera.Snap(player, level, screenWidth, screenHeight);
        camera.Shake();
        return;
    }

    // 주인공이 쿠나이를 놓았으면 종류에 맞는 쿠나이를 새로 만들어 던진다.
    // 중앙 쿠나이만 돌진에 사용하고, 이전 각성 투척의 후속 공격은 유지한다.
    Player::ThrowRequest request;
    if (player.ConsumeThrow(request))
    {
        foxKunai.Retire(std::move(kunai));
        kunai = CreateKunai(request.kind, kunaiResources, request.awakened);
        kunai->ThrowAt(request.startX, request.startY, request.startX + request.directionX,
                       request.startY + request.directionY, level, enemies);
        foxKunai.Spread(*kunai, kunaiResources);
        if (request.dashOnStick)
            kunai->RequestDash();
    }

    // 적을 먼저 움직여야, 적에게 박힌 쿠나이가 이번 프레임의 적 위치를 따라간다.
    for (const std::unique_ptr<Enemy>& enemy : enemies)
    {
        enemy->Update(deltaTime, player.GetFeetX(), player.GetFeetY());
    }
    RemoveGoneEnemies();
    // 순회가 끝난 뒤 소환수를 추가한다. 방을 나갈 때 남을 보스 포인터는 저장하지 않는다.
    InkPainter* painter = nullptr;
    for (const auto& e : enemies)
        if (e->IsBoss()) { painter = dynamic_cast<InkPainter*>(e.get()); break; }
    if (painter) painter->SyncArena(level,enemies,player.GetFeetY());

    plumBurst.Update(deltaTime);
    stamina.Update(deltaTime);
    const bool wasFlying = kunai->IsFlying();
    const auto foxHit = foxKunai.Update(*kunai, deltaTime, level, enemies, plumBurst);
    if (wasFlying && painter && kunai->HitStone())
    {
        painter->BreakStone(level);
        plumBurst.Spawn(kunai->GetSurfaceX(),kunai->GetSurfaceY(),2);
        kunai->Remove();
        camera.Shake(.12f);
    }
    if (wasFlying && kunai->IsStuck())
        gameAudio->Play(stickSound, 0.88f);
    else if (wasFlying && kunai->IsStuckInEnemy())
        gameAudio->Play(inkStickSound, 0.68f);

    // 판정: 몸 밀어내기 → 칼 맞히기 → 적 할퀴기. 숫자와 규칙은 Game/Combat.cpp
    // 칼을 먼저 본다: 같은 순간이면 주인공 칼이 이기고, 맞은 적의 할퀴기는 끊긴다.
    Combat::PushEnemiesOutOfPlayer(player, enemies);
    const Combat::HitFeedback attack = Combat::ResolvePlayerAttack(player, enemies, plumBurst, stamina);
    const float healthBefore = player.GetHealthRatio();
    const Combat::HitFeedback hurt = Combat::ResolveEnemyAttacks(player, enemies, stamina);
    const Combat::HitFeedback blast = Combat::ResolveKunaiExplosion(*kunai, enemies, plumBurst);
    RecordCombat(deltaTime,player.GetHealthRatio() < healthBefore);
    if (painter && painter->IsDead() && !player.IsDead())
    {
        level.seals.clear();
        kunai->Remove();
        camera.Shake(.22f);
        plumBurst.Spawn(painter->GetFeetX(),painter->GetFeetY()-80,3);
        ending.Begin(*gameAudio,device,record,static_cast<long long>(playTime));
        cleared = true;
        clearSaved = SaveGame();
        return;
    }
    hitStopRemaining = std::max({hitStopRemaining, attack.hitStop, hurt.hitStop, blast.hitStop, foxHit.hitStop});
    camera.Shake(std::max({attack.shake, hurt.shake, blast.shake, foxHit.shake}));
    if (hurt.perfectDodge)
    {
        slowMotionRemaining = SlowMotionTime;
    }

    if (!player.IsDead())
    {
        awakening.Charge(attack.foxCharge + (hurt.perfectDodge ? 15 : 0));
        if (!awakening.Unlocked() && level.Rules().awakenTrigger)
        {
            for (const auto& enemy : enemies)
                if (enemy->IsBoss() && enemy->HealthRatio() <= .5f)
                {
                    awakening.Activate(player, true);
                    SaveGame();
                    break;
                }
        }
    }

    if (player.ConsumeImpact())
    {
        camera.FollowDash();
        gameAudio->Play(blinkSound, 0.78f);
        hitStopRemaining = std::max(hitStopRemaining, HitStopTime);
        camera.Shake();
    }
}

void Game::RemoveGoneEnemies()
{
    // 다 흩어진 적은 목록에서 뺀다.
    for (auto it = enemies.begin(); it != enemies.end(); )
    {
        if ((*it)->IsGone())
        {
            kunai->ForgetEnemy(it->get());  // erase 전에: 이 적에 박힌 쿠나이도 없앤다
            foxKunai.ForgetEnemy(it->get());
            player.ForgetEnemy(it->get());
            it = enemies.erase(it);        // 빼고, 그 다음 적을 받는다
        }
        else
        {
            ++it;                          // 안 뺐으면 다음 적으로
        }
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

void Game::Draw(SpriteRenderer& spriteRenderer) const
{
    if (inMenu)
    {
        spriteRenderer.SetCameraOffset(0,0);
        menu.Draw(spriteRenderer, fadeTexture);
        return;
    }
    if (ending.Active() && !ending.Dissolving())
    {
        spriteRenderer.SetCameraOffset(0,0);
        ending.Draw(spriteRenderer,fadeTexture,enemyResources.ringTexture,screenWidth,screenHeight);
        return;
    }
    if (cutscene.IsPlaying())
    {
        cutscene.Draw(spriteRenderer, screenWidth, screenHeight);
        return;
    }
    
    // 세계 좌표 - 카메라 = 화면 좌표. 픽셀아트가 흔들리지 않게 정수 픽셀로 맞춘다.
    camera.Apply(spriteRenderer);
    if (IntroducingPainter())
        spriteRenderer.SetZoom(painterIntro.Zoom());
    level.Draw(spriteRenderer, camera.X(), camera.Y(), screenWidth, screenHeight);
    if (const auto* point = level.Shrine())
        shrine.Draw(spriteRenderer, point->x, point->y);
    if (inEntrance)
    {
        const float dim = std::min(1.0f, (BossBase::EntranceTime - introTime) / 0.6f);
        const SpriteTint dusk{0.04f, 0.01f, 0.1f, 1, 0.42f * dim};
        spriteRenderer.Draw(fadeTexture, camera.X() - 12, camera.Y() - 12, screenWidth + 24, screenHeight + 24,
                            false, {}, 0, dusk);
    }
    for (const auto& door : level.GetDoors())
    {
        const bool hunt = HuntProgress() >= 0 && door.name == "east";
        if ((inEntrance && !IntroducingPainter()) || (!door.requiresClear && !hunt))
            continue;
        const float x = (door.area.left + door.area.right) * 0.5f;
        if (DoorLocked(door))
        {
            SpriteTint seal;
            seal.g = seal.b = 0.15f;
            const bool shrineDoor = level.Rules().finale;
            if (shrineDoor)
            {
                seal.fill = 1.f;
                seal.r = .94f;
                seal.b = .46f;
            }
            const float size = shrineDoor ? 50.f : 72.f;
            spriteRenderer.Draw(enemyResources.ringTexture, x - size*.5f,
                                shrineDoor ? door.area.top + 8 : door.area.bottom - 100,
                                size, size, false, UvRect{}, 0.0f, seal);
        }
        else
        {
            spriteRenderer.Draw(enemyResources.markTexture, x - 24, door.area.bottom - 88, 48, 48, false,
                                {0, 0, 1.0f / 3.0f, 1});
        }
    }
    for (const std::unique_ptr<Enemy>& enemy : enemies)
    {
        if (forestDialogue.IsPlaying())
            forestDialogue.DrawEnemy(spriteRenderer, *enemy);
        else if (inEntrance && enemy->IsBoss())
            enemy->DrawEntrance(spriteRenderer, introTime);
        else
            enemy->Draw(spriteRenderer);
    }
    awakening.DrawTails(spriteRenderer, fadeTexture, player);
    player.Draw(spriteRenderer);
    awakening.DrawStar(spriteRenderer, fadeTexture);
    foxKunai.Draw(spriteRenderer, fadeTexture, kunaiResources, enemies, level);
    kunai->Draw(spriteRenderer);      // 캐릭터 앞에 보이게
    plumBurst.Draw(spriteRenderer);  // 터지는 빛은 맨 위에

    spriteRenderer.SetZoom(1.f);
    // 화면에 붙어 있는 UI는 카메라·흔들림을 타지 않게 오프셋을 0으로 두고 그린다.
    spriteRenderer.SetCameraOffset(0.0f, 0.0f);
    if (ending.Active())
        ending.Draw(spriteRenderer,fadeTexture,enemyResources.ringTexture,screenWidth,screenHeight);
    else if (forestDialogue.IsPlaying())
        forestDialogue.Draw(spriteRenderer, fadeTexture, screenWidth, screenHeight);
    else if (inEntrance)
    {
        SpriteTint bars;
        bars.r = bars.g = bars.b = 0;
        bars.fill = 1;
        const float h = 70 * std::min(1.0f, (BossBase::EntranceTime - introTime) / 0.35f);
        spriteRenderer.Draw(fadeTexture, 0, 0, screenWidth, h, false, {}, 0, bars);
        spriteRenderer.Draw(fadeTexture, 0, screenHeight - h, screenWidth, h, false, {}, 0, bars);
        if (IntroducingPainter())
            painterIntro.Draw(spriteRenderer,enemyResources.stroke,screenWidth,screenHeight);
    }
    else if (!paused)
    {
        hud.Draw(spriteRenderer, fadeTexture, screenWidth, screenHeight, stamina, kunaiResources, enemies, player.GetHealthRatio(), player.IsAwakened());
        for (const auto& e : enemies)
        {
            const auto* painter = dynamic_cast<const InkPainter*>(e.get());
            if (!painter || painter->Hint()<0) continue;
            const auto& hint = painterHints[painter->Hint()];
            const float width = hint.Width()*.68f;
            spriteRenderer.Draw(fadeTexture,(screenWidth-width)*.5f-16,screenHeight-99,width+32,34,
                                false,{},0,{.05f,.01f,.09f,1,.85f});
            hint.Draw(spriteRenderer,(screenWidth-width)*.5f,screenHeight-97,.68f,512,1);
        }
        const int tip = tutorialTime > 0 && !player.IsDead() ? int((28.f-tutorialTime)/4.f) : -1;
        menu.DrawNotice(spriteRenderer,fadeTexture,notice,noticeTime,tip);
        if (!fade.Active() && !player.IsDead() && !awakening.Presenting())
        {
            const float x = player.GetFeetX();
            const auto* door = player.CanUseDoor() ? level.FindDoorAt(x,player.GetFeetY()) : nullptr;
            const bool atChasm = level.Rules().InDashHint(x);  // 맵의 hint dash 구간
            const bool bossFight = std::any_of(enemies.begin(), enemies.end(),
                                               [](const auto& enemy) { return enemy->IsBoss(); });
            const int hunt = HuntProgress();
            if (hunt >= 0 && (!door || door->automatic || DoorLocked(*door) ||
                              (door->name == entranceDoor && noticeTime > 0)))
                hud.DrawHunt(spriteRenderer,fadeTexture,screenWidth,hunt);
            else if (player.CanUseDoor() && !bossFight && (!door || door->name != entranceDoor || noticeTime <= 0))
                hud.DrawTravelHint(spriteRenderer,fadeTexture,screenWidth,door,!enemies.empty(),atChasm);
        }
        if (!player.IsDead())
            awakening.DrawUI(spriteRenderer, fadeTexture, screenWidth, screenHeight);
    }

    // 방 바꾸기: 화면 전체를 검게 덮는다 (UI까지 덮는다).
    const float darkness = fade.Darkness();
    if (darkness > 0.0f)
    {
        SpriteTint black;
        black.r = 0.0f;
        black.g = 0.0f;
        black.b = 0.0f;
        black.fill = 1.0f;
        black.opacity = darkness;
        spriteRenderer.Draw(fadeTexture, 0.0f, 0.0f, screenWidth, screenHeight, false, UvRect{}, 0.0f, black);
    }
    if (paused)
        menu.Draw(spriteRenderer,fadeTexture);
}
