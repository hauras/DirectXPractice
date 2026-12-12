#include "Game/World/Level.h"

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
    rectLines.clear();
    doors.clear();
    hasBackground = false;  // 방을 바꿀 때 지난 방 그림이 남지 않게
    std::wstring backgroundPath;
    std::string line;
    while (std::getline(file, line))
    {
        // 윈도우 줄바꿈(\r\n)의 \r을 떼어 낸다.
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        // 빈 줄과 "//"로 시작하는 설명 줄은 건너뛴다.
        if (line.empty() || line.compare(0, 2, "//") == 0)
        {
            continue;
        }
        // "rect 왼쪽 위 오른쪽 아래" 줄은 픽셀 사각형, 나머지는 타일 줄
        if (line.compare(0, 5, "rect ") == 0)
        {
            SolidRect rect;
            if (sscanf_s(line.c_str() + 5, "%f %f %f %f", &rect.left, &rect.top, &rect.right, &rect.bottom) != 4 ||
                rect.right <= rect.left || rect.bottom <= rect.top)
            {
                fprintf(stderr, "[Level] Bad rect line: %s\n", line.c_str());
                return false;
            }
            rectLines.push_back(rect);
            continue;
        }
        if (line.compare(0, 11, "background ") == 0)
        {
            const std::string relative = line.substr(11);
            backgroundPath.assign(relative.begin(), relative.end());  // 경로는 영어만 쓴다
            continue;
        }
        // door 줄과 exit 줄은 모양이 같다. exit는 닿기만 하면 넘어간다.
        const bool isDoor = line.compare(0, 5, "door ") == 0;
        const bool isExit = line.compare(0, 5, "exit ") == 0;
        if (isDoor || isExit)
        {
            char name[64] = {};
            char targetMap[128] = {};
            char targetDoor[64] = {};
            Door door;
            if (sscanf_s(line.c_str() + 5, "%63s %f %f %f %f %f %f %127s %63s",
                         name, static_cast<unsigned>(sizeof(name)),
                         &door.area.left, &door.area.top, &door.area.right, &door.area.bottom,
                         &door.arriveX, &door.arriveY,
                         targetMap, static_cast<unsigned>(sizeof(targetMap)),
                         targetDoor, static_cast<unsigned>(sizeof(targetDoor))) != 9)
            {
                fprintf(stderr, "[Level] Bad door line: %s\n", line.c_str());
                return false;
            }
            door.name = name;
            door.targetMap = targetMap;
            door.targetDoor = targetDoor;
            door.automatic = isExit;
            doors.push_back(door);
            continue;
        }
        tiles.push_back(line);
    }
    if (!backgroundPath.empty() && !LoadBackground(device, GetExecutableDirectory() + backgroundPath))
    {
        return false;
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

    // 충돌용 사각형: rect 줄 + '#' 칸. '#'은 한 줄에서 이어진 칸끼리 하나로 묶는다 (사각형 수를 줄인다).
    solids = rectLines;
    for (int row = 0; row < rows; ++row)
    {
        int column = 0;
        while (column < columns)
        {
            if (!IsSolidTile(column, row))
            {
                ++column;
                continue;
            }
            const int first = column;
            while (column < columns && IsSolidTile(column, row))
            {
                ++column;
            }
            solids.push_back({static_cast<float>(first) * TileSize, static_cast<float>(row) * TileSize,
                              static_cast<float>(column) * TileSize, static_cast<float>(row + 1) * TileSize});
        }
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

    // 적 자리 'E'(졸개)·'G'(방패 무사)·'C'(까마귀): 시작 위치처럼 그 칸의 가운데 아래(바닥)에 발을 둔다. 여러 개 둘 수 있다.
    enemySpawns.clear();
    for (int row = 0; row < rows; ++row)
    {
        for (int column = 0; column < static_cast<int>(tiles[row].size()); ++column)
        {
            const char cell = tiles[row][column];
            if (cell == 'E' || cell == 'G' || cell == 'C')
            {
                enemySpawns.push_back({(static_cast<float>(column) + 0.5f) * TileSize,
                                       static_cast<float>(row + 1) * TileSize, cell});
            }
        }
    }
    return true;
}

bool Level::LoadBackground(ID3D11Device* device, const std::wstring& path)
{
    hasBackground = backgroundTexture.Load(device, path);
    if (!hasBackground)
    {
        fprintf(stderr, "[Level] Failed to load background %ls.\n", path.c_str());
    }
    return hasBackground;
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

void Level::AddOutsideWalls(std::vector<SolidRect>& out) const
{
    // 스테이지 바깥 네 면을 아주 큰 사각형으로 친다 (왼쪽 벽, 오른쪽 벽, 하늘 천장, 땅 밑).
    constexpr float Far = 1.0e6f;
    const float width = GetWidth();
    const float height = GetHeight();
    out.push_back({-Far, -Far, 0.0f, Far});
    out.push_back({width, -Far, Far, Far});
    out.push_back({-Far, -Far, Far, 0.0f});
    out.push_back({-Far, height, Far, Far});
}

bool Level::FindSolidAt(float x, float y, SolidRect& rect) const
{
    // 점은 왼쪽·위 끝은 포함, 오른쪽·아래 끝은 포함하지 않는다. (칸 번호를 floor로 구하던 것과 같은 규칙)
    const auto contains = [x, y](const SolidRect& r)
    {
        return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
    };
    for (const SolidRect& solid : solids)
    {
        if (contains(solid))
        {
            rect = solid;
            return true;
        }
    }
    std::vector<SolidRect> outside;
    AddOutsideWalls(outside);
    for (const SolidRect& wall : outside)
    {
        if (contains(wall))
        {
            rect = wall;
            return true;
        }
    }
    return false;
}

bool Level::IsSolidAt(float x, float y) const
{
    SolidRect rect;
    return FindSolidAt(x, y, rect);
}

Level::Overlap Level::FindOverlap(float left, float top, float right, float bottom) const
{
    // 끝끼리 딱 맞닿은 것은 겹친 게 아니다. 그래야 바닥 위에 딱 서 있을 때 바닥과 "겹친다"고 보지 않는다.
    Overlap result;
    const auto check = [&](const SolidRect& r)
    {
        if (left >= r.right || right <= r.left || top >= r.bottom || bottom <= r.top)
        {
            return;
        }
        if (!result.hit)
        {
            result.hit = true;
            result.minLeft = r.left;
            result.maxRight = r.right;
            result.minTop = r.top;
            result.maxBottom = r.bottom;
            return;
        }
        result.minLeft = std::min(result.minLeft, r.left);
        result.maxRight = std::max(result.maxRight, r.right);
        result.minTop = std::min(result.minTop, r.top);
        result.maxBottom = std::max(result.maxBottom, r.bottom);
    };

    for (const SolidRect& solid : solids)
    {
        check(solid);
    }
    std::vector<SolidRect> outside;
    AddOutsideWalls(outside);
    for (const SolidRect& wall : outside)
    {
        check(wall);
    }
    return result;
}

bool Level::OverlapsSolid(float left, float top, float right, float bottom) const
{
    return FindOverlap(left, top, right, bottom).hit;
}

const Level::Door* Level::FindDoorAt(float x, float y) const
{
    for (const Door& door : doors)
    {
        if (x >= door.area.left && x < door.area.right && y >= door.area.top && y <= door.area.bottom)
        {
            return &door;
        }
    }
    return nullptr;
}

const Level::Door* Level::FindDoor(const std::string& name) const
{
    for (const Door& door : doors)
    {
        if (door.name == name)
        {
            return &door;
        }
    }
    return nullptr;
}

void Level::Draw(SpriteRenderer& spriteRenderer, float cameraX, float cameraY,
                 float screenWidth, float screenHeight) const
{
    const int firstColumn = std::max(0, static_cast<int>(std::floor(cameraX / TileSize)));
    const int lastColumn = std::min(columns - 1, static_cast<int>(std::floor((cameraX + screenWidth) / TileSize)));
    const int firstRow = std::max(0, static_cast<int>(std::floor(cameraY / TileSize)));
    const int lastRow = std::min(rows - 1, static_cast<int>(std::floor((cameraY + screenHeight) / TileSize)));

    SpriteTint tileTint;
    if (hasBackground)
    {
        // 배경 그림을 1:1로 왼쪽 위에 붙인다. 그림이 스테이지보다 조금 작으면(타일 칸 수에 맞춰
        // 스테이지가 몇 픽셀 더 크다) 그림 맨 아래 줄·맨 오른쪽 줄을 늘려서 남는 곳을 채운다.
        const float width = static_cast<float>(backgroundTexture.GetWidth());
        const float height = static_cast<float>(backgroundTexture.GetHeight());
        spriteRenderer.Draw(backgroundTexture, 0.0f, 0.0f, width, height, false, UvRect{});
        if (GetHeight() > height)
        {
            const UvRect lastRow{0.0f, (height - 1.0f) / height, 1.0f, 1.0f / height};
            spriteRenderer.Draw(backgroundTexture, 0.0f, height, width, GetHeight() - height, false, lastRow);
        }
        if (GetWidth() > width)
        {
            const UvRect lastColumn{(width - 1.0f) / width, 0.0f, 1.0f / width, 1.0f};
            spriteRenderer.Draw(backgroundTexture, width, 0.0f, GetWidth() - width, GetHeight(), false, lastColumn);
        }
        if (!showTiles)
        {
            return;
        }
        // 맞춰 보기용: 밝은 청록으로 칠하고 배경이 비쳐 보이게
        tileTint.r = 0.3f;
        tileTint.g = 1.0f;
        tileTint.b = 0.9f;
        tileTint.fill = 1.0f;
        tileTint.opacity = 0.35f;
    }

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
                                TileSize, TileSize, false, surface ? top : inner, 0.0f, tileTint);
        }
    }

    // rect 줄로 적은 막힌 곳: 그림이 없으니 속 칸 그림을 늘려 칠한다.
    // 배경이 있을 때는 위에서 정한 청록 반투명, 없을 때는 타일과 같은 색.
    for (const SolidRect& rect : rectLines)
    {
        if (rect.right < cameraX || rect.left > cameraX + screenWidth ||
            rect.bottom < cameraY || rect.top > cameraY + screenHeight)
        {
            continue;
        }
        spriteRenderer.Draw(tileTexture, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                            false, inner, 0.0f, tileTint);
    }

    // 문은 맞춰 보기(F1)일 때만 분홍으로 보여 준다.
    if (hasBackground && showTiles)
    {
        SpriteTint doorTint;
        doorTint.r = 1.0f;
        doorTint.g = 0.4f;
        doorTint.b = 0.8f;
        doorTint.fill = 1.0f;
        doorTint.opacity = 0.4f;
        for (const Door& door : doors)
        {
            spriteRenderer.Draw(tileTexture, door.area.left, door.area.top, door.area.right - door.area.left,
                                door.area.bottom - door.area.top, false, inner, 0.0f, doorTint);
        }
    }
}
