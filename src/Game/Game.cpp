#include "Game/Game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Audio.h"
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Game/Combat.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    // 돌진이 도착한 순간의 손맛: 게임을 아주 잠깐 멈추고(히트스톱) 화면을 흔든다.
    constexpr float HitStopTime = 0.05f;
    constexpr float ShakeTime = 0.12f;
    constexpr float ShakeStrength = 4.0f;  // 처음 흔들림 크기 (픽셀). 시간이 지나며 0으로 줄어든다
    // 칼이 적에게 맞았을 때의 멈춤·흔들림·스태미나 숫자는 Game/Combat.cpp에 있다.

    // 완벽 회피 슬로모션: 이 시간(실제 시간) 동안 게임이 이 비율로 느리게 흐른다.
    constexpr float SlowMotionTime = 0.3f;
    constexpr float SlowMotionScale = 0.3f;

    // 카메라: 캐릭터를 부드럽게 따라간다. 값이 클수록 빨리 따라붙는다.
    constexpr float CameraFollow = 10.0f;
    constexpr float CameraFeetRatio = 0.65f;  // 발이 화면 위에서부터 이 비율 높이에 오게 한다

    float ClampCamera(float value, float levelSize, float screenSize)
    {
        // 스테이지 밖이 보이지 않게 자른다. 스테이지가 화면보다 작으면 0에 둔다.
        return std::max(0.0f, std::min(value, levelSize - screenSize));
    }
}

bool Game::Initialize(ID3D11Device* device, Audio& audio, float newScreenWidth, float newScreenHeight)
{
    screenWidth = newScreenWidth;
    screenHeight = newScreenHeight;

    // 1스테이지 방 A: 매화 숲 + 바깥 성문. 맵 파일은 배경에 그려진 바닥·계단·성벽에 맞춰 짰다.
    // (예전 시험용 맵은 assets/levels/stage1.txt에 그대로 남아 있다)
    const std::wstring folder = GetExecutableDirectory();
    if (!level.Load(device, folder + L"assets\\levels\\stage1_room_a.txt") ||
        !level.LoadBackground(device, folder + L"assets\\backgrounds\\stage1\\room-a.png"))
    {
        fputs("[Game] Level load failed.\n", stderr);
        return false;
    }

    if (!player.Initialize(device, audio))
    {
        fputs("[Game] Player initialization failed.\n", stderr);
        return false;
    }
    player.SetLevel(&level);
    player.SetFeetPosition(level.GetStartX(), level.GetStartY());

    // 적: 그림·소리는 한 번만 불러 두고, 맵의 'E' 자리마다 적을 하나씩 만든다.
    if (!enemyResources.Load(device, audio))
    {
        fputs("[Game] Enemy initialization failed.\n", stderr);
        return false;
    }
    for (const Level::SpawnPoint& spawn : level.GetEnemySpawns())
    {
        auto enemy = std::make_unique<Enemy>(enemyResources);
        enemy->SetLevel(&level);  // 없으면 벽·바닥을 모른다 (중력·충돌이 안 걸림)
        enemy->SetFeetPosition(spawn.x, spawn.y);
        enemies.push_back(std::move(enemy));
    }

    if (!kunaiResources.Load(device) || !plumBurst.Initialize(device) || !stamina.Initialize(device) ||
        !kunaiSelector.Initialize(device))
    {
        fputs("[Game] Kunai / plum burst / stamina bar initialization failed.\n", stderr);
        return false;
    }
    // 처음엔 주머니 안의 기본 쿠나이 (화면에는 없다)
    kunai = CreateKunai(KunaiKind::Normal, kunaiResources);

    // 처음엔 카메라를 캐릭터 위치에 바로 맞춘다.
    cameraX = ClampCamera(player.GetFeetX() - screenWidth * 0.5f, level.GetWidth(), screenWidth);
    cameraY = ClampCamera(player.GetFeetY() - screenHeight * CameraFeetRatio, level.GetHeight(), screenHeight);
    return true;
}

void Game::Update(const Input& input, float deltaTime, float newScreenWidth, float newScreenHeight)
{
    screenWidth = newScreenWidth;
    screenHeight = newScreenHeight;

    // F1: 충돌 타일을 배경 위에 겹쳐 보기 (맵이 그림에 맞는지 확인용)
    if (input.WasPressed(VK_F1))
    {
        level.SetShowTiles(!level.IsShowingTiles());
    }

    if (hitStopRemaining > 0.0f)
    {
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
        UpdateWorld(input, worldDelta);
    }

    UpdateShake(deltaTime);
    UpdateCamera(deltaTime);

    // UI는 멈춤·슬로모션과 상관없이 실제 시간으로 움직인다.
    kunaiSelector.Update(deltaTime, player.GetSelectedKunai(), stamina.GetValue());
}

void Game::UpdateWorld(const Input& input, float deltaTime)
{
    player.SetCamera(cameraX, cameraY);
    player.Update(input, deltaTime, *kunai, stamina);

    // 주인공이 쿠나이를 놓았으면 종류에 맞는 쿠나이를 새로 만들어 던진다.
    // 예전 쿠나이는 unique_ptr이 알아서 지운다. player.Update가 끝난 뒤라 안전하다.
    Player::ThrowRequest request;
    if (player.ConsumeThrow(request))
    {
        kunai = CreateKunai(request.kind, kunaiResources);
        kunai->Throw(request.startX, request.startY, request.directionX, request.directionY);
    }

    // 적을 먼저 움직여야, 적에게 박힌 쿠나이가 이번 프레임의 적 위치를 따라간다.
    for (const std::unique_ptr<Enemy>& enemy : enemies)
    {
        enemy->Update(deltaTime, player.GetFeetX(), player.GetFeetY());
    }
    RemoveGoneEnemies();

    plumBurst.Update(deltaTime);
    stamina.Update(deltaTime);
    kunai->Update(deltaTime, level, enemies);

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
            kunai->ForgetEnemy(it->get());  // 쿠나이가 이 적에게 박혀 있었으면 쿠나이도 없앤다 (erase 전에!)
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
    const float follow = std::min(1.0f, CameraFollow * deltaTime);
    cameraX += (targetX - cameraX) * follow;
    cameraY += (targetY - cameraY) * follow;
}

void Game::Draw(SpriteRenderer& spriteRenderer) const
{
    // 세계 좌표 - 카메라 = 화면 좌표. 픽셀아트가 흔들리지 않게 정수 픽셀로 맞춘다.
    spriteRenderer.SetCameraOffset(std::round(-cameraX) + shakeX, std::round(-cameraY) + shakeY);
    level.Draw(spriteRenderer, cameraX, cameraY, screenWidth, screenHeight);
    for (const std::unique_ptr<Enemy>& enemy : enemies)
    {
        enemy->Draw(spriteRenderer);
    }
    player.Draw(spriteRenderer);
    kunai->Draw(spriteRenderer);      // 쿠나이가 캐릭터 앞에 보이도록 나중에 그린다
    plumBurst.Draw(spriteRenderer);  // 터지는 빛은 맨 위에

    // 화면에 붙어 있는 UI는 카메라·흔들림을 타지 않게 오프셋을 0으로 두고 그린다.
    spriteRenderer.SetCameraOffset(0.0f, 0.0f);
    stamina.Draw(spriteRenderer);
    kunaiSelector.Draw(spriteRenderer, kunaiResources, screenHeight);
}
