#include "Game/Game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Audio.h"
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Game/Characters/PlayerTuning.h"
#include "Game/Enemies/Boss/BossBase.h"

namespace
{
    constexpr float SlowMotionScale = .3f;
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
    chainFlight = audio.Load(L"chain_flight.wav");
    chainCut = audio.Load(L"chain_cut.wav");
    chainFinish = audio.Load(L"chain_finish.wav");
    stickSound = audio.Load(L"kunai_stick.wav");
    inkStickSound = audio.Load(L"kunai_ink.wav");
    blinkSound = audio.Load(L"kunai_blink.wav");
    music.Initialize(audio);

    // 엔딩·화공 등장의 그림·소리는 여기서 한 번만 불러 둔다. (방마다 부르면 소리가 계속 쌓인다)
    return chainHint.Prepare(device,L"R  연쇄") && executeHint.Prepare(device,L"R  처형") &&
           awakening.Initialize(device, audio) && menu.Initialize(device, audio) &&
           ending.Prepare(device, audio) && painterIntro.Prepare(device, audio) && prelude.Prepare(device,audio);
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

void Game::UpdateMenu(const Input& input, float deltaTime)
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
}

void Game::UpdateEnding(const Input& input, float deltaTime)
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
}

void Game::UpdateEntrance(const Input& input, float deltaTime)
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
}

void Game::Update(const Input& input, float deltaTime, float newScreenWidth, float newScreenHeight)
{
    screenWidth = newScreenWidth;
    screenHeight = newScreenHeight;
    camera.SetShakeEnabled(menu.ShakeEnabled());
    if (inMenu) return UpdateMenu(input,deltaTime);
    if (ending.Active()) return UpdateEnding(input,deltaTime);
    if (paused) return UpdatePause(input,deltaTime);
    if (input.WasPressed(VK_ESCAPE) && !cutscene.IsPlaying() && !forestDialogue.IsPlaying() &&
        !player.IsDead() && !fade.Active())
    {
        menu.Pause(!inEntrance && !prelude.Active() && !awakening.Presenting());
        paused = true;
        return;
    }
    noticeTime = std::max(0.f,noticeTime-deltaTime);
    if (prelude.Active())
    {
        music.FadeToSilence(deltaTime);
        const bool skip = input.WasPressed(VK_SPACE);
        if (prelude.Update(deltaTime,skip,player,enemies,camera))
        {
            camera.Snap(player,level,screenWidth,screenHeight);
            awakening.Activate(player,true,prelude.Repeat());
            if (skip)
            {
                awakening.AdvanceIntro(0,true);
                prelude.AdvanceRise(0,1,true,enemies,camera);
                FinishTigerReversal();
            }
            if (!prelude.Repeat()) SaveGame();
        }
        return;
    }
    if (!cutscene.IsPlaying() && !forestDialogue.IsPlaying() && !player.IsDead() && !fade.Active() && !inEntrance && !awakening.Presenting())
    {
        playTime += deltaTime;
        tutorialTime = std::max(0.f,tutorialTime-deltaTime);
    }
    if (IntroducingPainter() || (awakening.Rising() && awakening.RiseProgress()<.5f))
        music.FadeToSilence(deltaTime);
    else
        music.Update(deltaTime, cutscene.IsPlaying() || (awakening.Presenting() && !awakening.Rising()), forestDialogue.IsPlaying(),
                 forestDialogue.IsRising(), enemies, player.GetFeetX(), player.GetFeetY(),
                 awakening.Active() && (!awakening.Presenting() || awakening.Rising()));
    if (awakening.Presenting())
    {
        const bool skip = input.WasPressed(VK_SPACE);
        awakening.AdvanceIntro(deltaTime, skip);
        if (awakening.Rising() || !awakening.Presenting())
            prelude.AdvanceRise(deltaTime,awakening.Rising() ? awakening.RiseProgress() : 1.f,skip,enemies,camera);
        if (!awakening.Presenting()) FinishTigerReversal();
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

    if (inEntrance) return UpdateEntrance(input,deltaTime);
    UpdateGameplay(input,deltaTime);
}

void Game::BufferInput(const Input& input)
{
    if (input.WasRightClicked())
    {
        // 멈춘 동안에도 카메라는 움직이므로 클릭한 월드 좌표를 보관한다.
        buffered.throwKunai = true;
        buffered.aimX = input.GetMouseX() + camera.X();
        buffered.aimY = input.GetMouseY() + camera.Y();
    }
    buffered.attack |= input.WasLeftClicked();
    buffered.dash |= input.WasPressed(PlayerTuning::DashKey);
    buffered.dodge |= input.WasPressed(PlayerTuning::DodgeKey);
    buffered.jump |= input.WasPressed(PlayerTuning::JumpKey);
}

Input Game::ReplayBufferedInput(const Input& input)
{
    Input resumed = input;
    // 재개하는 프레임에 새로 던졌으면 새 조준점을 쓴다.
    if (buffered.throwKunai && !input.WasRightClicked())
    {
        resumed.OnMouseMove(buffered.aimX - camera.X(), buffered.aimY - camera.Y());
        resumed.OnRightButtonDown();
    }
    if (buffered.attack)
        resumed.OnLeftButtonDown();
    // 계속 누르고 있던 키도 "방금 눌림"이 되도록 뗐다가 다시 누른다.
    const auto press = [&resumed](int key)
    {
        resumed.OnKeyUp(key);
        resumed.OnKeyDown(key);
    };
    if (buffered.dash)
        press(PlayerTuning::DashKey);
    if (buffered.dodge)
        press(PlayerTuning::DodgeKey);
    if (buffered.jump)
        press(PlayerTuning::JumpKey);
    buffered = {};
    return resumed;
}

void Game::UpdateGameplay(const Input& input, float deltaTime)
{
    if (!fade.Active() && !player.IsDead() && input.WasPressed('Q'))
        bufferedAwakening = true;
    if (fade.FadingOut())
    {
        // 방을 떠나는 중: 게임을 멈추고 화면만 어두워진다.
    }
    else if (hitStopRemaining > 0.0f)
    {
        BufferInput(input);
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
        if (buffered.Any())
            UpdateWorld(ReplayBufferedInput(input), worldDelta);
        else
            UpdateWorld(input, worldDelta);
    }

    if (ending.Active() || prelude.Active()) return;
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
