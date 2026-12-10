#pragma once
#include <d3d11.h>
#include <string>
#include <vector>
#include "Graphics/Texture.h"

class SpriteRenderer;

// 타일로 된 스테이지. 텍스트 파일 한 글자가 타일 한 칸이다.
//   '#' 막힌 칸(바닥, 벽, 발판, 천장)   '.' 빈칸   'P' 시작 위치(이 칸의 바닥에 발을 둔다)
//   'E' 적 자리(여러 개 가능, 바닥에 발을 둔다)
// 스테이지 바깥은 모두 막힌 칸으로 본다. 그래서 따로 벽을 두르지 않아도 밖으로 못 나간다.
class Level
{
public:
    static constexpr float TileSize = 32.0f;

    Level() = default;

    Level(const Level&) = delete;
    Level& operator=(const Level&) = delete;

    bool Load(ID3D11Device* device, const std::wstring& path);

    // 타일 좌표 (칸 번호)
    bool IsSolidTile(int column, int row) const;
    // 세계 좌표(픽셀)의 한 점이 막힌 칸 안인지
    bool IsSolidAt(float x, float y) const;
    // 사각형 [left, right) x [top, bottom)이 막힌 칸과 겹치는지
    bool OverlapsSolid(float left, float top, float right, float bottom) const;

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
    std::vector<std::string> tiles;  // tiles[row][column]
    int columns = 0;
    int rows = 0;
    float startX = 0.0f;
    float startY = 0.0f;
    std::vector<SpawnPoint> enemySpawns;

    Texture tileTexture;  // 2칸: 0 = 속, 1 = 윗면(위가 빈칸인 칸)
};
