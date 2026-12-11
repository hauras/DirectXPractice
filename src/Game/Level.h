#pragma once
#include <d3d11.h>
#include <string>
#include <vector>
#include "Graphics/Texture.h"

class SpriteRenderer;

// 스테이지. 텍스트 파일에서 두 가지로 막힌 곳(바닥, 벽, 발판, 천장)을 정한다.
// 1) 타일 줄: 한 글자가 32px 한 칸이다. 줄 수 × 글자 수가 스테이지 크기다.
//    '#' 막힌 칸   '.' 빈칸   'P' 시작 위치(이 칸의 바닥에 발을 둔다)   'E' 적 자리(여러 개 가능)
// 2) 사각형 줄: "rect 왼쪽 위 오른쪽 아래" (픽셀). 그려진 배경에 맞춰 픽셀 단위로 정확히 막을 때 쓴다.
//    예) rect 0 555 2176 736  → 위쪽 면(발이 닿는 높이)이 555인 바닥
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

    Level(const Level&) = delete;
    Level& operator=(const Level&) = delete;

    bool Load(ID3D11Device* device, const std::wstring& path);

    // 그려진 배경 한 장 (방 전체 크기, 1:1로 왼쪽 위에 붙인다). 있으면 타일 대신 이걸 그린다.
    // 충돌은 맵 파일의 rect 줄을 배경에 그려진 바닥·벽에 맞춰 적는다.
    bool LoadBackground(ID3D11Device* device, const std::wstring& path);
    // 배경이 있을 때 막힌 곳을 반투명 청록으로 겹쳐 보여 줄지 (맞춰 보기용, F1)
    void SetShowTiles(bool show) { showTiles = show; }
    bool IsShowingTiles() const { return showTiles; }

    // 세계 좌표(픽셀)의 한 점이 막힌 곳 안인지
    bool IsSolidAt(float x, float y) const;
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

    // 적이 처음 서 있을 발 위치. 맵의 'E' 칸마다 하나.
    struct SpawnPoint
    {
        float x = 0.0f;
        float y = 0.0f;
    };
    const std::vector<SpawnPoint>& GetEnemySpawns() const { return enemySpawns; }

    // 화면에 보이는 칸만 그린다. (cameraX, cameraY)는 화면 왼쪽 위의 세계 좌표다.
    void Draw(SpriteRenderer& spriteRenderer, float cameraX, float cameraY,
              float screenWidth, float screenHeight) const;

private:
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

    Texture tileTexture;  // 2칸: 0 = 속, 1 = 윗면(위가 빈칸인 칸)
    Texture backgroundTexture;
    bool hasBackground = false;
    bool showTiles = false;
};
