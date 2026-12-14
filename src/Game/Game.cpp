#include "Game/Game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Audio.h"
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Game/Combat.h"
#include "Game/Enemies/Crow.h"
#include "Game/Enemies/InkEnemy.h"
#include "Game/Enemies/InkRaider.h"
#include "Game/Enemies/ShieldGuardian.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    // 돌진이 도착한 순간의 손맛: 게임을 아주 잠깐 멈추고(히트스톱) 화면을 흔든다.
    constexpr float HitStopTime = 0.05f;
    constexpr float ShakeTime = 0.12f;
    constexpr float ShakeStrength = 4.0f;  // 처음 흔들림 크기 (픽셀). 시간이 지나며 0으로 줄어든다

    // 완벽 회피 슬로모션: 이 시간(실제 시간) 동안 게임이 이 비율로 느리게 흐른다.
    constexpr float SlowMotionTime = 0.3f;
    constexpr float SlowMotionScale = 0.3f;

    // 카메라: 캐릭터를 부드럽게 따라간다. 값이 클수록 빨리 따라붙는다.
    constexpr float CameraFollow = 10.0f;
    constexpr float CameraFeetRatio = 0.65f;  // 발이 화면 위에서부터 이 비율 높이에 오게 한다

    // 방 바꾸기
    constexpr const char* StartMap = "stage1_room_a.txt";
    constexpr int DoorKey = 'W';         // 문 안에서 누르면 들어간다 (↑도 됨)
    constexpr float FadeOutTime = 0.2f;  // 검게 덮이는 시간 (그동안 게임은 멈춤)
    constexpr float FadeInTime = 0.25f;  // 새 방에서 밝아지는 시간

    float ClampCamera(float value, float levelSize, float screenSize)
    {
        // 스테이지 밖이 보이지 않게 자른다. 스테이지가 화면보다 작으면 0에 둔다.
        return std::max(0.0f, std::min(value, levelSize - screenSize));
    }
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
        !kunaiSelector.Initialize(device) ||
        !fadeTexture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\ui_white.png"))
    {
        fputs("[Game] Kunai / plum burst / stamina bar initialization failed.\n", stderr);
        return false;
    }

    if (!cutscene.Play(device, GetExecutableDirectory() + L"assets\\cutscenes\\opening\\", {
        {L"01-legend.png", L"오래전, 한 화공의 원한이 먹에 깃들었다.\n그의 붓끝에서 태어난 것들은 산을 집어삼켰다."},
        {L"02-seal.png", L"아홉 꼬리를 가진 여우가 자신의 힘을 나누어\n저주받은 먹을 봉인했다."},
        {L"03-village.png", L"그리고 오랜 세월이 흘렀다.\n사람들은 그날의 재앙을 잊어갔다."},
        {L"04-bead-v3.png", L"「……어째서 구슬의 빛이……?」"},
        {L"05-rupture.png", L"「설마…… 봉인이 깨진 건가?」"}
    }))
        return false;

    gameAudio = &audio;
    const auto typingSound = audio.Load(L"dialogue_string.wav");
    cutscene.SetTypingSound(typingSound);
    if (!forestDialogue.Prepare(device, audio, typingSound))
        return false;
    stickSound = audio.Load(L"kunai_stick.wav");
    inkStickSound = audio.Load(L"kunai_ink.wav");
    blinkSound = audio.Load(L"kunai_blink.wav");
    if (!audio.LoadMusic(L"fortress_ink_chase.wav"))
        fputs("[Game] Background music unavailable.\n", stderr);

    // 1스테이지 방 A: 매화 숲 + 바깥 성문. 성문으로 방 B(산성 안)에 간다.
    return LoadRoom(StartMap, "");
}

bool Game::LoadRoom(const std::string& mapFile, const std::string& doorName)
{
    const std::wstring path = GetExecutableDirectory() + L"assets\\levels\\" +
                              std::wstring(mapFile.begin(), mapFile.end());
    if (!level.Load(device, path))
    {
        fprintf(stderr, "[Game] Room load failed: %s\n", mapFile.c_str());
        return false;
    }

    // 숲에서는 작게, 성문을 통과하면 같은 곡을 이어서 크게 재생한다.
    gameAudio->SetMusicVolume(mapFile == StartMap ? 0.18f : 0.36f);

    // 쿠나이를 먼저 새로 (지난 방 적에게 박혀 있었을 수 있으니 적을 지우기 전에), 그다음 적을 새로 세운다.
    // 지난 방 적은 다시 들어오면 되살아난다 (아직 방마다 기억하지 않는다).
    kunai = CreateKunai(KunaiKind::Normal, kunaiResources);
    bufferedThrow = bufferedDash = dashCamera = false;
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
        // 맵 글자로 종류를 고른다. 목록은 Enemy를 가리키므로 자식(방패 무사)도 함께 담긴다.
        std::unique_ptr<Enemy> enemy;
        if (spawn.kind == 'G')
        {
            enemy = std::make_unique<ShieldGuardian>(enemyResources);
        }
        else if (spawn.kind == 'C')
        {
            enemy = std::make_unique<Crow>(enemyResources);
        }
        else if (spawn.kind == 'A' || spawn.kind == 'M' || spawn.kind == 'B')
        {
            enemy = std::make_unique<InkRaider>(enemyResources, spawn.kind, enemies);
        }
        else if (spawn.kind == 'S' || spawn.kind == 'D' || spawn.kind == 'T' || spawn.kind == 'F')
        {
            enemy = std::make_unique<InkEnemy>(enemyResources, spawn.kind);
        }
        else
        {
            enemy = std::make_unique<Enemy>(enemyResources);
        }
        enemy->SetLevel(&level);  // 없으면 벽·바닥을 모른다 (중력·충돌이 안 걸림)
        enemy->SetFeetPosition(spawn.x, spawn.kind == 'C' ? spawn.y : spawnY(spawn.x, spawn.y));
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
    if (!doorName.empty() && !door)
    {
        fprintf(stderr, "[Game] Door '%s' not found in %s. Using start.\n", doorName.c_str(), mapFile.c_str());
    }
    if (door)
    {
        player.EnterRoom(door->arriveX, door->arriveY);
    }
    else
    {
        player.EnterRoom(level.GetStartX(), spawnY(level.GetStartX(), level.GetStartY()));
    }

    // 지난 방의 멈춤·흔들림·슬로모션은 끊고, 카메라는 주인공 위치에 바로 맞춘다.
    hitStopRemaining = 0.0f;
    slowMotionRemaining = 0.0f;
    shakeRemaining = 0.0f;
    cameraX = ClampCamera(player.GetFeetX() - screenWidth * 0.5f, level.GetWidth(), screenWidth);
    cameraY = ClampCamera(player.GetFeetY() - screenHeight * CameraFeetRatio, level.GetHeight(), screenHeight);
    return true;
}

void Game::TryEnterDoor(const Input& input)
{
    if (fade != Fade::None)
    {
        return;
    }
    const Level::Door* door = level.FindDoorAt(player.GetFeetX(), player.GetFeetY());
    if (!door || (door->requiresClear && !enemies.empty()))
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
    fade = Fade::Out;
    fadeTime = 0.0f;
}

void Game::UpdateFade(float deltaTime)
{
    if (fade == Fade::None)
    {
        return;
    }
    fadeTime += deltaTime;
    if (fade == Fade::Out && fadeTime >= FadeOutTime)
    {
        // 다 어두워졌다: 방을 바꾸고 밝아지기 시작. 못 불러오면 지금 방에 그대로 남는다.
        LoadRoom(pendingMap, pendingDoor);
        fade = Fade::In;
        fadeTime = 0.0f;
    }
    else if (fade == Fade::In && fadeTime >= FadeInTime)
    {
        fade = Fade::None;
    }
}

void Game::Update(const Input& input, float deltaTime, float newScreenWidth, float newScreenHeight)
{
    screenWidth = newScreenWidth;
    screenHeight = newScreenHeight;

    if (cutscene.IsPlaying())
    {
        cutscene.Update(input, deltaTime, *gameAudio);
        if (!cutscene.IsPlaying())
        {
            fade = Fade::In;
            fadeTime = 0;
        }
        return;
    }
    if (forestDialogue.IsPlaying())
    {
        if (fade == Fade::In)
            UpdateFade(deltaTime);
        else
            forestDialogue.Update(input, deltaTime, *gameAudio);
        return;
    }
    
    if (input.WasPressed(VK_F1))
    {
        level.SetShowTiles(!level.IsShowingTiles());
    }

    if (inEntrance)
    {
        UpdateFade(deltaTime);
        if (fade == Fade::None)
        {
            const float oldTime = introTime;
            introTime += deltaTime;
            if ((oldTime < 1.1f && introTime >= 1.1f) || (oldTime < 2.95f && introTime >= 2.95f))
            {
                enemyResources.audio->Play(enemyResources.guardBreakSound, 0.8f, oldTime < 1.1f ? 0.9f : 0.65f);
                shakeRemaining = 0.16f;
            }
            if (input.WasPressed(VK_SPACE) || introTime >= InkEnemy::EntranceTime)
                inEntrance = false;
        }
        UpdateShake(deltaTime);
        return;
    }
    if (fade == Fade::Out)
    {
        // 방을 떠나는 중: 게임을 멈추고 화면만 어두워진다.
    }
    else if (hitStopRemaining > 0.0f)
    {
        // 멈춘 동안에도 카메라는 움직이므로 클릭한 월드 좌표를 보관한다.
        if (input.WasRightClicked())
        {
            bufferedThrow = true;
            bufferedAimX = input.GetMouseX() + cameraX;
            bufferedAimY = input.GetMouseY() + cameraY;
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
                resumed.OnMouseMove(bufferedAimX - cameraX, bufferedAimY - cameraY);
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

    // 문은 멈칫(히트스톱) 중에도 본다. 누른 순간이 멈칫 프레임이면 입력을 놓치기 때문.
    TryEnterDoor(input);
    UpdateFade(deltaTime);
    UpdateShake(deltaTime);
    UpdateCamera(deltaTime);

    // UI는 멈춤·슬로모션과 상관없이 실제 시간으로 움직인다.
    kunaiSelector.Update(deltaTime, player.GetSelectedKunai(), stamina.GetValue());
}

void Game::UpdateWorld(const Input& input, float deltaTime)
{
    player.SetCamera(cameraX, cameraY);
    level.UpdatePendulums(deltaTime);
    player.Update(input, deltaTime, *kunai, stamina);
    const auto* hazard = level.FindHazardAt(player.GetFeetX(), player.GetFeetY());
    if (!hazard)
        hazard = level.HitPendulum(player.GetFeetX(), player.GetFeetY(),
                                    player.GetBodyHalfWidth(), player.GetBodyHeight());
    if (hazard)
    {
        player.EnterRoom(hazard->safeX, hazard->safeY);
        kunai = CreateKunai(KunaiKind::Normal, kunaiResources);
        shakeRemaining = ShakeTime;
        cameraX = ClampCamera(hazard->safeX - screenWidth * 0.5f, level.GetWidth(), screenWidth);
        cameraY = ClampCamera(hazard->safeY - screenHeight * CameraFeetRatio, level.GetHeight(), screenHeight);
        return;
    }

    // 주인공이 쿠나이를 놓았으면 종류에 맞는 쿠나이를 새로 만들어 던진다.
    // 지난 쿠나이는 unique_ptr이 지운다. player.Update가 끝난 뒤라 안전하다.
    Player::ThrowRequest request;
    if (player.ConsumeThrow(request))
    {
        kunai = CreateKunai(request.kind, kunaiResources);
        kunai->ThrowAt(request.startX, request.startY, request.startX + request.directionX,
                       request.startY + request.directionY, level, enemies);
        if (request.dashOnStick)
            kunai->RequestDash();
    }

    // 적을 먼저 움직여야, 적에게 박힌 쿠나이가 이번 프레임의 적 위치를 따라간다.
    for (const std::unique_ptr<Enemy>& enemy : enemies)
    {
        enemy->Update(deltaTime, player.GetFeetX(), player.GetFeetY());
    }
    RemoveGoneEnemies();

    plumBurst.Update(deltaTime);
    stamina.Update(deltaTime);
    const bool wasFlying = kunai->IsFlying();
    kunai->Update(deltaTime, level, enemies);
    if (wasFlying && kunai->IsStuck())
        gameAudio->Play(stickSound, 0.88f);
    else if (wasFlying && kunai->IsStuckInEnemy())
        gameAudio->Play(inkStickSound, 0.68f);

    // 판정: 몸 밀어내기 → 칼 맞히기 → 적 할퀴기. 숫자와 규칙은 Game/Combat.cpp
    // 칼을 먼저 본다: 같은 순간이면 주인공 칼이 이기고, 맞은 적의 할퀴기는 끊긴다.
    Combat::PushEnemiesOutOfPlayer(player, enemies);
    const Combat::HitFeedback attack = Combat::ResolvePlayerAttack(player, enemies, plumBurst, stamina);
    const Combat::HitFeedback hurt = Combat::ResolveEnemyAttacks(player, enemies, stamina);
    const Combat::HitFeedback blast = Combat::ResolveKunaiExplosion(*kunai, enemies, plumBurst);
    hitStopRemaining = std::max({hitStopRemaining, attack.hitStop, hurt.hitStop, blast.hitStop});
    shakeRemaining = std::max({shakeRemaining, attack.shake, hurt.shake, blast.shake});
    if (hurt.perfectDodge)
    {
        slowMotionRemaining = SlowMotionTime;
    }

    if (player.ConsumeImpact())
    {
        dashCamera = true;
        gameAudio->Play(blinkSound, 0.78f);
        hitStopRemaining = std::max(hitStopRemaining, HitStopTime);
        shakeRemaining = std::max(shakeRemaining, ShakeTime);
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
            player.ForgetEnemy(it->get());
            it = enemies.erase(it);        // 빼고, 그 다음 적을 받는다
        }
        else
        {
            ++it;                          // 안 뺐으면 다음 적으로
        }
    }
}

void Game::UpdateShake(float deltaTime)
{
    // 흔들림은 남은 시간에 비례해 점점 약해진다. 픽셀아트라 정수 픽셀로만 흔든다.
    shakeX = 0.0f;
    shakeY = 0.0f;
    if (shakeRemaining > 0.0f)
    {
        const float strength = ShakeStrength * (shakeRemaining / ShakeTime);
        shakeX = std::round(shakeDirection(shakeRandom) * strength);
        shakeY = std::round(shakeDirection(shakeRandom) * strength);
        shakeRemaining -= deltaTime;
    }
}

void Game::UpdateCamera(float deltaTime)
{
    // 카메라는 캐릭터 쪽으로 남은 거리의 일정 비율씩 다가간다. 빠른 돌진 뒤에도 부드럽게 따라붙는다.
    const float targetX = ClampCamera(player.GetFeetX() - screenWidth * 0.5f, level.GetWidth(), screenWidth);
    const float targetY = ClampCamera(player.GetFeetY() - screenHeight * CameraFeetRatio,
                                      level.GetHeight(), screenHeight);
    const float follow = dashCamera ? 0.80f : std::min(1.0f, CameraFollow * deltaTime);
    cameraX += (targetX - cameraX) * follow;
    cameraY += (targetY - cameraY) * follow;
    if (dashCamera)
    {
        // 화면 폭보다 긴 이동에서도 도착 지점과 주변 지형을 즉시 보여 준다.
        cameraX = std::max(targetX - 0.14f * screenWidth, std::min(cameraX, targetX + 0.14f * screenWidth));
        cameraY = std::max(targetY - 0.12f * screenHeight, std::min(cameraY, targetY + 0.12f * screenHeight));
        dashCamera = false;
    }
}

void Game::Draw(SpriteRenderer& spriteRenderer) const
{
    if (cutscene.IsPlaying())
    {
        cutscene.Draw(spriteRenderer, screenWidth, screenHeight);
        return;
    }
    
    // 세계 좌표 - 카메라 = 화면 좌표. 픽셀아트가 흔들리지 않게 정수 픽셀로 맞춘다.
    spriteRenderer.SetCameraOffset(std::round(-cameraX) + shakeX, std::round(-cameraY) + shakeY);
    level.Draw(spriteRenderer, cameraX, cameraY, screenWidth, screenHeight);
    if (inEntrance)
    {
        const float dim = std::min(1.0f, (InkEnemy::EntranceTime - introTime) / 0.6f);
        const SpriteTint dusk{0.04f, 0.01f, 0.1f, 1, 0.42f * dim};
        spriteRenderer.Draw(fadeTexture, cameraX - 12, cameraY - 12, screenWidth + 24, screenHeight + 24,
                            false, {}, 0, dusk);
    }
    for (const auto& door : level.GetDoors())
    {
        if (inEntrance || !door.requiresClear)
            continue;
        const float x = (door.area.left + door.area.right) * 0.5f;
        if (!enemies.empty())
        {
            SpriteTint seal;
            seal.g = seal.b = 0.15f;
            spriteRenderer.Draw(enemyResources.ringTexture, x - 36, door.area.bottom - 100,
                                72, 72, false, UvRect{}, 0.0f, seal);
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
    player.Draw(spriteRenderer);
    kunai->Draw(spriteRenderer);      // 캐릭터 앞에 보이게
    plumBurst.Draw(spriteRenderer);  // 터지는 빛은 맨 위에

    // 화면에 붙어 있는 UI는 카메라·흔들림을 타지 않게 오프셋을 0으로 두고 그린다.
    spriteRenderer.SetCameraOffset(0.0f, 0.0f);
    if (forestDialogue.IsPlaying())
        forestDialogue.Draw(spriteRenderer, fadeTexture, screenWidth, screenHeight);
    else if (inEntrance)
    {
        SpriteTint bars;
        bars.r = bars.g = bars.b = 0;
        bars.fill = 1;
        const float h = 70 * std::min(1.0f, (InkEnemy::EntranceTime - introTime) / 0.35f);
        spriteRenderer.Draw(fadeTexture, 0, 0, screenWidth, h, false, {}, 0, bars);
        spriteRenderer.Draw(fadeTexture, 0, screenHeight - h, screenWidth, h, false, {}, 0, bars);
    }
    else
    {
        stamina.Draw(spriteRenderer);
        kunaiSelector.Draw(spriteRenderer, kunaiResources, screenHeight);
        for (const auto& enemy : enemies)
        {
            if (!enemy->IsBoss() || enemy->IsDead())
                continue;
            const float width = screenWidth * 0.48f;
            const float x = (screenWidth - width) * 0.5f;
            SpriteTint bar{0.12f, 0.05f, 0.18f, 1, 1};
            spriteRenderer.Draw(fadeTexture, x - 3, screenHeight - 39, width + 6, 15, false, {}, 0, bar);
            bar = {0.87f, 0.18f, 0.33f, 1, 1};
            spriteRenderer.Draw(fadeTexture, x, screenHeight - 36, width * enemy->HealthRatio(), 9, false, {}, 0, bar);
        }
    }

    // 방 바꾸기: 화면 전체를 검게 덮는다 (UI까지 덮는다).
    float darkness = 0.0f;
    if (fade == Fade::Out)
    {
        darkness = std::min(1.0f, fadeTime / FadeOutTime);
    }
    else if (fade == Fade::In)
    {
        darkness = 1.0f - std::min(1.0f, fadeTime / FadeInTime);
    }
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
}
