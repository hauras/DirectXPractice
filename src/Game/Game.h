#pragma once
#include "Game/World/Camera2D.h"
#include "Game/World/FoxfireShrine.h"
#include <string>
#include "Core/Audio.h"
#include "Game/GameMusic.h"
#include "Game/Awakening.h"
#include "Game/Effects/FadeEffect.h"
#include "Game/Cinematics/Cutscene.h"
#include "Game/Cinematics/PainterIntro.h"
#include "Game/Cinematics/Ending.h"
#include "Game/Cinematics/AwakeningPrelude.h"
#include "Game/Cinematics/ForestDialogue.h"
#include "Game/Enemies/Enemy.h"
#include "Game/Kunai/Kunai.h"
#include "Game/Kunai/FoxKunai.h"
#include "Game/UI/GameHUD.h"
#include "Game/UI/MainMenu.h"
#include "Game/World/Level.h"
#include "Game/Characters/Player.h"
#include "Game/Effects/PlumBurst.h"
#include "Game/UI/StaminaBar.h"
#include "Game/Save/SaveManager.h"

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
    bool Fullscreen() const { return menu.Fullscreen(); }
    int WindowWidth() const { return menu.WindowWidth(); }
    void SetFullscreen(bool value) { menu.SetFullscreen(value); }

private:
    static constexpr const char* StartMap = "stage1_room_a.txt";
    static constexpr float FadeOutTime = .2f;
    static constexpr float FadeInTime = .25f;
    bool StartNewGame();
    MainMenu menu;
    bool inMenu = true;
    bool paused = false;
    double playTime = 0;
    RunRecord record;
    struct ChainState
    {
        int links = 0;
        float linkTimeout = 0;
        float remaining = 0;
        float cut = 0, x = 0, y = 0;  // 처형 베기 연출: 남은 시간과 자리
        static constexpr float CutTime = 0.23f;
    } chain;
    Audio::SoundId chainFlight = Audio::InvalidSound, chainCut = Audio::InvalidSound, chainFinish = Audio::InvalidSound;
    TextRenderer chainHint, executeHint;
    const Enemy* ChainTarget() const;
    void UpdateChain(const Input& input,float dt);
    void DrawChain(SpriteRenderer& renderer) const;
    void DrawChainHint(SpriteRenderer& renderer) const;     // 적 머리 위 "R 연쇄 / 처형"
    void DrawExecutionCut(SpriteRenderer& renderer) const;  // 처형한 자리의 칼빛과 먹물
    int combo = 0;
    float comboTime = 0;
    int HuntProgress() const;
    bool DoorLocked(const Level::Door& door) const;
    void RecordCombat(float dt, bool tookDamage);
    float noticeTime = 0, tutorialTime = 0;
    int notice = 0;
    void UpdatePause(const Input& input, float dt);
    void UpdateMenu(const Input& input, float dt);
    void UpdateEnding(const Input& input, float dt);
    void UpdateEntrance(const Input& input, float dt);
    void UpdateGameplay(const Input& input, float dt);
    void DrawWorld(SpriteRenderer& renderer) const;
    void DrawOverlay(SpriteRenderer& renderer) const;
    void FinishTigerReversal();
    void UpdateWorld(const Input& input, float deltaTime);  // 히트스톱이 아닐 때만 흐르는 부분
    // 방을 불러와 적을 새로 세우고 주인공을 둔다. doorName이 비어 있으면 맵의 시작 위치(P)에.
    bool LoadRoom(const std::string& mapFile, const std::string& doorName, bool restoreShrine = false);
    void TryEnterDoor(const Input& input);  // 문 안에서 W/↑를 누르면 어두워지기 시작
    void UpdateFade(float deltaTime);       // 어두워짐 → 방 바꾸기 → 밝아짐
    void RemoveGoneEnemies();

    // 선언 순서 = 만들어지는 순서. 지워질 때는 거꾸로라서,
    // 가리킴을 받는 쪽(level, enemyResources)이 가리키는 쪽(player, enemies)보다 위에 있어야 한다.
    Level level;
    FoxfireShrine shrine;
    Audio* gameAudio = nullptr;
    GameMusic music;
    Awakening awakening;
    AwakeningPrelude prelude;
    bool tigerReversalPlayed = false;
    bool bufferedAwakening = false;
    Audio::SoundId stickSound = Audio::InvalidSound;
    Audio::SoundId inkStickSound = Audio::InvalidSound;
    Audio::SoundId blinkSound = Audio::InvalidSound;
    Player player;
    EnemyResources enemyResources;
    TextRenderer painterHints[5];
    EnemyList enemies;
    float introTime = 0.0f;
    bool inEntrance = false;
    PainterIntro painterIntro;
    Ending ending;
    bool cleared = false;
    bool clearSaved = false;
    bool IntroducingPainter() const { return inEntrance && level.Rules().finale; }
    // 쿠나이 그림은 쿠나이보다 위에: 지울 때 쿠나이가 먼저 지워지고 그림이 나중에 지워진다.
    KunaiResources kunaiResources;
    // 던질 때마다 종류에 맞게 새로 만든다. 처음부터 늘 하나 있어서 nullptr일 때가 없다.
    std::unique_ptr<Kunai> kunai;
    FoxKunai foxKunai;
    PlumBurst plumBurst;  // 주인공보다 나중에 그려야 가려지지 않는다
    StaminaBar stamina;
    GameHUD hud;

    ID3D11Device* device = nullptr;  // 방을 바꿀 때 새 맵·배경 그림을 불러오려고 들고 있는다

    // 방 바꾸기 화면 어두워짐
    FadeEffect fade;
    std::string pendingMap;   // 다 어두워지면 갈 방
    std::string pendingDoor;
    std::string currentMap;
    std::string entranceDoor;
    Texture fadeTexture;      // 흰 1칸 그림을 검게 칠해서 화면 전체를 덮는다
    Cutscene cutscene;
    ForestDialogue forestDialogue;

    SaveManager saveManager;

    bool SaveGame(bool automatic = true);
    bool LoadGame();
    
    float screenWidth = 0.0f;
    float screenHeight = 0.0f;
    Camera2D camera;
    // 히트스톱 중에 누른 입력. 시간이 다시 흐르는 첫 프레임에 넣어 준다.
    struct BufferedInput
    {
        bool attack = false;
        bool throwKunai = false;
        bool dash = false;
        bool dodge = false;
        bool jump = false;
        float aimX = 0.0f;  // 투척을 누른 순간의 조준점 (월드 좌표)
        float aimY = 0.0f;

        bool Any() const { return attack || throwKunai || dash || dodge || jump; }
    } buffered;
    void BufferInput(const Input& input);
    Input ReplayBufferedInput(const Input& input);

    float hitStopRemaining = 0.0f;
    float slowMotionRemaining = 0.0f;  // 완벽 회피 슬로모션 남은 시간 (실제 시간)

};
