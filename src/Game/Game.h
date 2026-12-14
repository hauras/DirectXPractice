#pragma once
#include <random>
#include <string>
#include "Core/Audio.h"
#include "Game/Cinematics/Cutscene.h"
#include "Game/Cinematics/ForestDialogue.h"
#include "Game/Enemies/Enemy.h"
#include "Game/Kunai/Kunai.h"
#include "Game/UI/KunaiSelector.h"
#include "Game/World/Level.h"
#include "Game/Characters/Player.h"
#include "Game/Effects/PlumBurst.h"
#include "Game/UI/StaminaBar.h"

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
    // 방을 불러와 적을 새로 세우고 주인공을 둔다. doorName이 비어 있으면 맵의 시작 위치(P)에.
    bool LoadRoom(const std::string& mapFile, const std::string& doorName);
    void TryEnterDoor(const Input& input);  // 문 안에서 W/↑를 누르면 어두워지기 시작
    void UpdateFade(float deltaTime);       // 어두워짐 → 방 바꾸기 → 밝아짐
    void RemoveGoneEnemies();
    void UpdateCamera(float deltaTime);
    void UpdateShake(float deltaTime);

    // 선언 순서 = 만들어지는 순서. 지워질 때는 거꾸로라서,
    // 가리킴을 받는 쪽(level, enemyResources)이 가리키는 쪽(player, enemies)보다 위에 있어야 한다.
    Level level;
    Audio* gameAudio = nullptr;
    Audio::SoundId stickSound = Audio::InvalidSound;
    Audio::SoundId inkStickSound = Audio::InvalidSound;
    Audio::SoundId blinkSound = Audio::InvalidSound;
    Player player;
    EnemyResources enemyResources;
    EnemyList enemies;
    float introTime = 0.0f;
    bool inEntrance = false;
    // 쿠나이 그림은 쿠나이보다 위에: 지울 때 쿠나이가 먼저 지워지고 그림이 나중에 지워진다.
    KunaiResources kunaiResources;
    // 던질 때마다 종류에 맞게 새로 만든다. 처음부터 늘 하나 있어서 nullptr일 때가 없다.
    std::unique_ptr<Kunai> kunai;
    PlumBurst plumBurst;  // 주인공보다 나중에 그려야 가려지지 않는다
    StaminaBar stamina;
    KunaiSelector kunaiSelector;  // 왼쪽 아래 쿠나이 고르기 표시

    ID3D11Device* device = nullptr;  // 방을 바꿀 때 새 맵·배경 그림을 불러오려고 들고 있는다

    // 방 바꾸기 화면 어두워짐
    enum class Fade
    {
        None,
        Out,  // 검게 덮이는 중 (게임은 멈춤). 다 덮이면 방을 바꾼다
        In,   // 새 방에서 밝아지는 중 (게임은 흐름)
    };
    Fade fade = Fade::None;
    float fadeTime = 0.0f;  // 지금 단계가 된 뒤 지난 시간
    std::string pendingMap;   // 다 어두워지면 갈 방
    std::string pendingDoor;
    Texture fadeTexture;      // 흰 1칸 그림을 검게 칠해서 화면 전체를 덮는다
    Cutscene cutscene;
    ForestDialogue forestDialogue;
    
    float screenWidth = 0.0f;
    float screenHeight = 0.0f;
    float cameraX = 0.0f;  // 화면 왼쪽 위의 세계 좌표
    float cameraY = 0.0f;
    bool dashCamera = false;
    bool bufferedThrow = false;
    bool bufferedDash = false;
    float bufferedAimX = 0.0f, bufferedAimY = 0.0f;

    float hitStopRemaining = 0.0f;
    float slowMotionRemaining = 0.0f;  // 완벽 회피 슬로모션 남은 시간 (실제 시간)
    float shakeRemaining = 0.0f;
    float shakeX = 0.0f;  // 이번 프레임의 흔들림 (정수 픽셀)
    float shakeY = 0.0f;
    std::mt19937 shakeRandom{2026};
    std::uniform_real_distribution<float> shakeDirection{-1.0f, 1.0f};
};
