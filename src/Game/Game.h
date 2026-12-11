#pragma once
#include <random>
#include "Game/Enemy.h"
#include "Game/Kunai.h"
#include "Game/KunaiSelector.h"
#include "Game/Level.h"
#include "Game/Player.h"
#include "Game/PlumBurst.h"
#include "Game/StaminaBar.h"

class Audio;
class Input;
class SpriteRenderer;
struct ID3D11Device;

// 게임 한 판 (언리얼의 World + GameMode 쯤).
// 맵·주인공·적·쿠나이·이펙트·HUD·카메라·히트스톱을 갖고 순서대로 갱신하고 그린다.
// main은 창·렌더러·소리 장치를 만들고, 매 프레임 Update와 Draw만 부른다.
class Game
{
public:
    Game() = default;
    // 주인공·적이 맵(level)의 주소를 들고 있으므로 복사·이동하면 안 된다.
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    // audio는 Game보다 오래 살아야 한다 (주인공·적이 소리를 낼 때 가리킨다).
    bool Initialize(ID3D11Device* device, Audio& audio, float screenWidth, float screenHeight);

    // 화면 크기는 창 크기가 바뀔 수 있어서 매 프레임 받는다. Draw도 이 크기를 쓴다.
    void Update(const Input& input, float deltaTime, float screenWidth, float screenHeight);
    void Draw(SpriteRenderer& spriteRenderer) const;

private:
    void UpdateWorld(const Input& input, float deltaTime);  // 히트스톱이 아닐 때만 흐르는 부분
    void RemoveGoneEnemies();
    void UpdateCamera(float deltaTime);
    void UpdateShake(float deltaTime);

    // 선언 순서 = 만들어지는 순서. 지워질 때는 거꾸로라서,
    // 가리킴을 받는 쪽(level, enemyResources)이 가리키는 쪽(player, enemies)보다 위에 있어야 한다.
    Level level;
    Player player;
    EnemyResources enemyResources;
    EnemyList enemies;
    // 쿠나이 그림은 쿠나이보다 위에: 지울 때 쿠나이가 먼저 지워지고 그림이 나중에 지워진다.
    KunaiResources kunaiResources;
    // 던질 때마다 종류에 맞게 새로 만든다 (기본/폭화). 처음부터 늘 하나 있어서 nullptr일 때가 없다.
    std::unique_ptr<Kunai> kunai;
    PlumBurst plumBurst;  // 주인공보다 나중에 그려야 가려지지 않는다
    StaminaBar stamina;
    KunaiSelector kunaiSelector;  // 왼쪽 아래 쿠나이 고르기 표시

    float screenWidth = 0.0f;
    float screenHeight = 0.0f;
    float cameraX = 0.0f;  // 화면 왼쪽 위의 세계 좌표
    float cameraY = 0.0f;

    float hitStopRemaining = 0.0f;
    float slowMotionRemaining = 0.0f;  // 완벽 회피 슬로모션 남은 시간 (실제 시간)
    float shakeRemaining = 0.0f;
    float shakeX = 0.0f;  // 이번 프레임의 흔들림 (정수 픽셀)
    float shakeY = 0.0f;
    std::mt19937 shakeRandom{2026};
    std::uniform_real_distribution<float> shakeDirection{-1.0f, 1.0f};
};
