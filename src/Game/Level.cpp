#include "Game/Level.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"

bool Level::Load(ID3D11Device* device, const std::wstring& path)
{
    if (!tileTexture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\tile.png"))
    {
        fputs("[Level] Failed to load tile.png.\n", stderr);
        return false;
    }

    std::ifstream file(path);
    if (!file)
    {
        fprintf(stderr, "[Level] Failed to open %ls.\n", path.c_str());
        return false;
    }

    tiles.clear();
    std::string line;
    while (std::getline(file, line))
    {
        // 윈도우 줄바꿈(\r\n)의 \r을 떼어 낸다.
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        if (!line.empty())
        {
            tiles.push_back(line);
        }
    }

    rows = static_cast<int>(tiles.size());
    columns = 0;
    for (const std::string& row : tiles)
    {
        columns = std::max(columns, static_cast<int>(row.size()));
    }
    if (rows == 0 || columns == 0)
    {
        fprintf(stderr, "[Level] %ls is empty.\n", path.c_str());
        return false;
    }

    // 시작 위치 'P': 그 칸의 가운데 아래(바닥)에 발을 둔다.
    for (int row = 0; row < rows; ++row)
    {
        const std::string::size_type column = tiles[row].find('P');
        if (column != std::string::npos)
        {
            startX = (static_cast<float>(column) + 0.5f) * TileSize;
            startY = static_cast<float>(row + 1) * TileSize;
        }
    }

    // 적 자리 'E': 시작 위치처럼 그 칸의 가운데 아래(바닥)에 발을 둔다. 여러 개 둘 수 있다.
    enemySpawns.clear();
    for (int row = 0; row < rows; ++row)
    {
        for (int column = 0; column < static_cast<int>(tiles[row].size()); ++column)
        {
            if (tiles[row][column] == 'E')
            {
                enemySpawns.push_back({(static_cast<float>(column) + 0.5f) * TileSize,
                                       static_cast<float>(row + 1) * TileSize});
            }
        }
    }
    return true;
}

bool Level::IsSolidTile(int column, int row) const
{
    if (column < 0 || row < 0 || column >= columns || row >= rows)
    {
        return true;  // 스테이지 바깥은 벽
    }
    const std::string& line = tiles[row];
    return column < static_cast<int>(line.size()) && line[column] == '#';
}

bool Level::IsSolidAt(float x, float y) const
{
    return IsSolidTile(static_cast<int>(std::floor(x / TileSize)),
                       static_cast<int>(std::floor(y / TileSize)));
}

bool Level::OverlapsSolid(float left, float top, float right, float bottom) const
{
    // 오른쪽·아래 끝은 포함하지 않는다. 그래야 바닥 위에 딱 서 있을 때 바닥과 "겹친다"고 보지 않는다.
    const int firstColumn = static_cast<int>(std::floor(left / TileSize));
    const int lastColumn = static_cast<int>(std::ceil(right / TileSize)) - 1;
    const int firstRow = static_cast<int>(std::floor(top / TileSize));
    const int lastRow = static_cast<int>(std::ceil(bottom / TileSize)) - 1;

    for (int row = firstRow; row <= lastRow; ++row)
    {
        for (int column = firstColumn; column <= lastColumn; ++column)
        {
            if (IsSolidTile(column, row))
            {
                return true;
            }
        }
    }
    return false;
}

void Level::Draw(SpriteRenderer& spriteRenderer, float cameraX, float cameraY,
                 float screenWidth, float screenHeight) const
{
    const int firstColumn = std::max(0, static_cast<int>(std::floor(cameraX / TileSize)));
    const int lastColumn = std::min(columns - 1, static_cast<int>(std::floor((cameraX + screenWidth) / TileSize)));
    const int firstRow = std::max(0, static_cast<int>(std::floor(cameraY / TileSize)));
    const int lastRow = std::min(rows - 1, static_cast<int>(std::floor((cameraY + screenHeight) / TileSize)));

    const UvRect inner{0.0f, 0.0f, 0.5f, 1.0f};
    const UvRect top{0.5f, 0.0f, 0.5f, 1.0f};

    for (int row = firstRow; row <= lastRow; ++row)
    {
        for (int column = firstColumn; column <= lastColumn; ++column)
        {
            if (!IsSolidTile(column, row))
            {
                continue;
            }
            // 위 칸이 비어 있으면 밟는 면이 보이는 그림을 쓴다.
            const bool surface = row == 0 || !IsSolidTile(column, row - 1);
            spriteRenderer.Draw(tileTexture,
                                static_cast<float>(column) * TileSize, static_cast<float>(row) * TileSize,
                                TileSize, TileSize, false, surface ? top : inner);
        }
    }
}
