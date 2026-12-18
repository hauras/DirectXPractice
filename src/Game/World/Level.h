#pragma once
#include <d3d11.h>
#include <string>
#include <vector>
#include "Graphics/Texture.h"
#include "Game/Enemies/EnemyType.h"

class SpriteRenderer;

// 스테이지. 텍스트 파일에서 두 가지로 막힌 곳(바닥, 벽, 발판, 천장)을 정한다.
// 1) 타일 줄: 한 글자가 32px 한 칸이다. 줄 수 × 글자 수가 스테이지 크기다.
//    '#' 막힌 칸   '.' 빈칸   'P' 시작 위치(이 칸의 바닥에 발을 둔다)   'E' 졸개 'G' 방패 무사 'C' 까마귀 자리(여러 개 가능)
// 2) 사각형 줄: "rect 왼쪽 위 오른쪽 아래" (픽셀). 그려진 배경에 맞춰 픽셀 단위로 정확히 막을 때 쓴다.
//    예) rect 0 555 2176 736  → 위쪽 면(발이 닿는 높이)이 555인 바닥
// 3) 배경 줄: "background 경로" (실행 파일 폴더 기준). 방마다 그림이 다르다.
// 4) 문 줄: "door 이름 왼쪽 위 오른쪽 아래 도착X 도착Y 갈맵 갈문이름"
//    문 사각형 안에서 W(또는 ↑)를 누르면 '갈맵'의 '갈문이름' 문의 도착 자리(발 위치)로 간다.
//    도착 자리 = 다른 방에서 이 문으로 들어왔을 때 서는 곳.
// 5) 끝 출구 줄: "exit 이름 왼쪽 위 오른쪽 아래 도착X 도착Y 갈맵 갈문이름" (문 줄과 같은 모양)
//    맵 끝에 두는 문. 사각형 안에 발이 닿기만 하면 W 없이 바로 넘어간다 (걸어서·뛰어서 모두).
//    도착 자리는 사각형 밖에 두어야 넘어오자마자 되돌아가지 않는다.
// '#' 칸도 불러올 때 사각형으로 바꿔서, 충돌은 모두 사각형으로 계산한다.
// 스테이지 바깥은 모두 막힌 곳으로 본다. 그래서 따로 벽을 두르지 않아도 밖으로 못 나간다.
class Level
{
public:
    static constexpr float TileSize = 32.0f;

    // 막힌 사각형 [left, right) x [top, bottom) (픽셀)
    struct SolidRect
    {
        float left = 0.0f;
        float top = 0.0f;
        float right = 0.0f;
        float bottom = 0.0f;
    };

    // 어떤 사각형과 겹친 막힌 곳들의 가장자리. 부딪힌 면에 몸을 딱 붙일 때 쓴다.
    struct Overlap
    {
        bool hit = false;
        float minLeft = 0.0f;    // 겹친 것들 중 가장 왼쪽 면 (오른쪽으로 가다 부딪히면 여기에 붙는다)
        float maxRight = 0.0f;   // 가장 오른쪽 면 (왼쪽으로 가다 부딪히면)
        float minTop = 0.0f;     // 가장 높은 윗면 (떨어지다 부딪히면 = 바닥)
        float maxBottom = 0.0f;  // 가장 낮은 아랫면 (올라가다 부딪히면 = 천장)
    };

    Level() = default;

    // 화공의 전투 중에만 나타나는 쿠나이 목표. 매화는 공중 발판, 벼루는 파괴 대상이다.
    struct Seal { float x, y; bool stone; };
    std::vector<Seal> seals;

    Level(const Level&) = delete;
    Level& operator=(const Level&) = delete;

    bool Load(ID3D11Device* device, const std::wstring& path,
              const std::string& requiredDoor = {}, bool requireShrine = false);

    // 그려진 배경 한 장 (방 전체 크기, 1:1로 왼쪽 위에 붙인다). 있으면 타일 대신 이걸 그린다.
    // 충돌은 맵 파일의 rect 줄을 배경에 그려진 바닥·벽에 맞춰 적는다.
    bool LoadBackground(ID3D11Device* device, const std::wstring& path);
    // 배경이 있을 때 막힌 곳을 반투명 청록으로 겹쳐 보여 줄지 (맞춰 보기용, F1)
    void SetShowTiles(bool show) { showTiles = show; }
    bool IsShowingTiles() const { return showTiles; }

    // 세계 좌표(픽셀)의 한 점이 막힌 곳 안인지
    bool IsSolidAt(float x, float y) const;
    bool IsPathBlocked(float x, float y, float endX, float endY) const;
    // 한 점이 막힌 곳 안이면 그 사각형을 알려 준다 (스테이지 바깥이면 바깥 벽 사각형)
    bool FindSolidAt(float x, float y, SolidRect& rect) const;
    // 사각형 [left, right) x [top, bottom)이 막힌 곳과 겹치는지
    bool OverlapsSolid(float left, float top, float right, float bottom) const;
    // 겹치는지 + 겹친 곳들의 가장자리
    Overlap FindOverlap(float left, float top, float right, float bottom) const;

    float GetWidth() const { return static_cast<float>(columns) * TileSize; }
    float GetHeight() const { return static_cast<float>(rows) * TileSize; }
    float GetStartX() const { return startX; }
    float GetStartY() const { return startY; }

    // 적의 발 위치와 생성할 종류
    struct SpawnPoint
    {
        float x = 0.0f;
        float y = 0.0f;
        EnemyType kind = EnemyType::Grunt;
    };
    const std::vector<SpawnPoint>& GetEnemySpawns() const { return enemySpawns; }

    // hazard left top right bottom safeX safeY
    struct Hazard
    {
        SolidRect area;
        float safeX, safeY;
    };
    const Hazard* FindHazardAt(float x, float y) const;
    void UpdatePendulums(float deltaTime);
    const Hazard* HitPendulum(float x, float y, float halfWidth, float height) const;

    // 다른 방으로 가는 문 (맵의 door 줄)
    struct Door
    {
        std::string name;
        SolidRect area;             // 이 안에 발이 있으면 들어갈 수 있다 (막힌 곳은 아님)
        float arriveX = 0.0f;       // 다른 방에서 이 문으로 왔을 때 설 발 위치
        float arriveY = 0.0f;
        std::string targetMap;      // assets/levels 안의 맵 파일 이름
        std::string targetDoor;     // 그 맵의 문 이름
        bool automatic = false;     // exit 줄이면 true: 닿기만 하면 넘어간다
        bool requiresClear = false; // seal 줄은 마지막 적이 사라지면 열린다
    };
    // 발 위치 (x, y)가 들어 있는 문. 없으면 nullptr
    const Door* FindDoorAt(float x, float y) const;
    const Door* FindDoor(const std::string& name) const;
    const std::vector<Door>& GetDoors() const { return doors; }
    struct ShrinePoint { float x = 0, y = 0; };
    const ShrinePoint* Shrine() const { return hasShrine ? &shrine : nullptr; }

    // 방마다 다른 규칙. 코드가 맵 파일 이름을 비교하지 않고 이 값을 본다.
    //   music forest|fortress|tiger|painter  배경음 (없으면 fortress)
    //   room awaken                          보스 체력이 절반이 되면 구미호 각성이 열린다
    //   room finale                          최종 보스 방: 체력 회복, 등장 대사, 엔딩
    //   hunt courtyard|rampart               요괴를 몇 마리 잡아야 east 문이 열린다 (기록 칸 이름)
    //   hint dash 왼쪽x 오른쪽x              이 구간에서 "쿠나이 → R 돌진" 안내를 띄운다
    enum class Music { Forest, Fortress, Tiger, Painter };
    struct RoomRules
    {
        Music music = Music::Fortress;
        bool awakenTrigger = false;
        bool finale = false;
        std::string hunt;  // 비어 있으면 처치 목표 없음
        struct Span { float left, right; };
        std::vector<Span> dashHints;
        bool InDashHint(float x) const
        {
            for (const Span& span : dashHints)
                if (x >= span.left && x < span.right) return true;
            return false;
        }
    };
    const RoomRules& Rules() const { return rules; }

    // 화면에 보이는 칸만 그린다. (cameraX, cameraY)는 화면 왼쪽 위의 세계 좌표다.
    void Draw(SpriteRenderer& spriteRenderer, float cameraX, float cameraY,
              float screenWidth, float screenHeight) const;

private:
    Level& operator=(Level&&) noexcept = default;
    bool LoadContents(ID3D11Device* device, const std::wstring& path);
    struct Pendulum
    {
        bool blade;
        float x, y, length, amplitude, period, phase;
        float angle = 0.0f;
        Hazard hit{};
        void Update(float deltaTime);
        void Draw(SpriteRenderer& renderer, const Texture& background) const;
    };
    std::vector<Pendulum> pendulums;
    bool IsSolidTile(int column, int row) const;  // '#' 칸인지 (그리기용)
    void AddOutsideWalls(std::vector<SolidRect>& out) const;  // 스테이지 바깥 네 면

    std::vector<std::string> tiles;  // tiles[row][column]
    std::vector<SolidRect> solids;   // 충돌은 전부 이걸로 계산한다 ('#' 칸 + rect 줄)
    std::vector<SolidRect> rectLines;  // 그중 rect 줄로 적은 것 (F1 그리기용)
    int columns = 0;
    int rows = 0;
    float startX = 0.0f;
    float startY = 0.0f;
    std::vector<SpawnPoint> enemySpawns;
    std::vector<Door> doors;
    ShrinePoint shrine;
    bool hasShrine = false;
    RoomRules rules;
    bool ParseRule(const std::string& line);  // music·room·hunt·hint 줄이면 읽고 true
    std::vector<Hazard> hazards;

    Texture tileTexture;  // 2칸: 0 = 속, 1 = 윗면(위가 빈칸인 칸)
    Texture backgroundTexture;
    struct InkDecal
    {
        int index;
        float x, y, width, height, opacity;
    };
    static constexpr const char* inkNames[] = {
        "wall-splash", "ceiling-drips", "creeping-roots", "puddle", "tiger-claws", "tiger-tracks"
    };
    Texture inkTextures[sizeof(inkNames) / sizeof(inkNames[0])];
    std::vector<InkDecal> inkDecals;
    bool hasBackground = false;
    bool showTiles = false;
};
