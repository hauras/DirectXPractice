#include "Game/World/Level.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <utility>
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    bool ParseEnemy(char cell, EnemyType& type)
    {
        switch (cell)
        {
        case 'E': type = EnemyType::Grunt; return true;
        case 'G': type = EnemyType::Guardian; return true;
        case 'C': type = EnemyType::Crow; return true;
        case 'S': type = EnemyType::Spitter; return true;
        case 'D': type = EnemyType::Disciple; return true;
        case 'T': type = EnemyType::Tiger; return true;
        case 'F': type = EnemyType::Painter; return true;
        case 'A': type = EnemyType::Archer; return true;
        case 'M': type = EnemyType::Shaman; return true;
        case 'B': type = EnemyType::Bomber; return true;
        default: return false;
        }
    }
}

bool Level::Load(ID3D11Device* device, const std::wstring& path,
                 const std::string& requiredDoor, bool requireShrine)
{
    Level next;
    if (!next.LoadContents(device, path))
        return false;
    if ((!requiredDoor.empty() && !next.FindDoor(requiredDoor)) || (requireShrine && !next.Shrine()))
        return false;
    next.showTiles = showTiles;
    *this = std::move(next);
    return true;
}

bool Level::ParseRule(const std::string& line)
{
    if (line == "music forest")   { rules.music = Music::Forest;   return true; }
    if (line == "music fortress") { rules.music = Music::Fortress; return true; }
    if (line == "music tiger")    { rules.music = Music::Tiger;    return true; }
    if (line == "music painter")  { rules.music = Music::Painter;  return true; }
    if (line == "room awaken")    { rules.awakenTrigger = true;    return true; }
    if (line == "room finale")    { rules.finale = true;           return true; }
    if (line.compare(0, 5, "hunt ") == 0)
    {
        rules.hunt = line.substr(5);
        return true;
    }
    RoomRules::Span span{};
    if (sscanf_s(line.c_str(), "hint dash %f %f", &span.left, &span.right) == 2)
    {
        rules.dashHints.push_back(span);
        return true;
    }
    return false;
}

bool Level::LoadContents(ID3D11Device* device, const std::wstring& path)
{
    rules = {};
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
    hasShrine = false;
    hazards.clear();
    pendulums.clear();
    hasBackground = false;  // 방을 바꿀 때 지난 방 그림이 남지 않게
    inkDecals.clear();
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
        if (ParseRule(line))
        {
            continue;
        }
        // "rect 왼쪽 위 오른쪽 아래" 줄은 픽셀 사각형, 나머지는 타일 줄
        if (line.compare(0, 7, "shrine ") == 0)
        {
            if (hasShrine || sscanf_s(line.c_str(), "shrine %f %f", &shrine.x, &shrine.y) != 2)
            {
                fprintf(stderr, "[Level] Invalid or duplicate shrine: %s\n", line.c_str());
                return false;
            }
            hasShrine = true;
            continue;
        }
        const bool blade = line.compare(0, 6, "blade ") == 0;
        if (blade || line.compare(0, 5, "ball ") == 0)
        {
            Pendulum p{};
            p.blade = blade;
            if (sscanf_s(line.c_str() + (blade ? 6 : 5), "%f %f %f %f %f %f %f %f",
                         &p.x, &p.y, &p.length, &p.amplitude, &p.period, &p.phase,
                         &p.hit.safeX, &p.hit.safeY) != 8 || p.length <= 40 || p.period <= 0)
            {
                fprintf(stderr, "[Level] Bad pendulum: %s\n", line.c_str());
                return false;
            }
            p.Update(0.0f);
            pendulums.push_back(p);
            continue;
        }
        if (line.compare(0, 7, "hazard ") == 0)
        {
            Hazard h{};
            auto& a = h.area;
            if (sscanf_s(line.c_str() + 7, "%f %f %f %f %f %f", &a.left, &a.top, &a.right, &a.bottom,
                         &h.safeX, &h.safeY) != 6 || a.left >= a.right || a.top >= a.bottom)
            {
                fprintf(stderr, "[Level] Bad hazard: %s\n", line.c_str());
                return false;
            }
            hazards.push_back(h);
            continue;
        }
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
        // ink name left top width height opacity. Negative width mirrors in place.
        if (line.compare(0, 4, "ink ") == 0)
        {
            char name[64]{};
            InkDecal decal{};
            if (sscanf_s(line.c_str()+4, "%63s %f %f %f %f %f", name, 64u,
                &decal.x, &decal.y, &decal.width, &decal.height, &decal.opacity) != 6 ||
                !decal.width || decal.height <= 0 || decal.opacity < 0 || decal.opacity > 1)
            {
                fprintf(stderr, "[Level] Bad ink decal: %s\n", line.c_str());
                return false;
            }
            const std::string key(name);
            const auto it = std::find(std::begin(inkNames), std::end(inkNames), key);
            if (it == std::end(inkNames))
            {
                fprintf(stderr, "[Level] Unknown ink decal: %s\n", name);
                return false;
            }
            decal.index = static_cast<int>(it - std::begin(inkNames));
            auto& tex = inkTextures[decal.index];
            if (!tex.GetShaderResourceView() &&
                !tex.Load(device, GetExecutableDirectory() + L"assets\\backgrounds\\ink\\" +
                    std::wstring(key.begin(), key.end()) + L".png"))
                return false;
            inkDecals.push_back(decal);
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
        const bool isSeal = line.compare(0, 5, "seal ") == 0;
        if (isDoor || isExit || isSeal)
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
            door.requiresClear = isSeal;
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
    seals.clear();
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
            EnemyType type;
            if (ParseEnemy(cell, type))
            {
                enemySpawns.push_back({(static_cast<float>(column) + 0.5f) * TileSize,
                                       static_cast<float>(row + 1) * TileSize, type});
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

bool Level::IsPathBlocked(float x, float y, float endX, float endY) const
{
    // 선분의 두 축이 같은 시점에 지형 안에 들어가는지 검사한다.
    for (const auto& rect : solids)
    {
        float enter = 0.0f, leave = 1.0f;
        const auto clip = [&](float start, float delta, float low, float high)
        {
            if (delta == 0.0f)
                return start >= low && start < high;
            const float a = (low - start) / delta, b = (high - start) / delta;
            enter = std::max(enter, std::min(a, b));
            leave = std::min(leave, std::max(a, b));
            return enter <= leave;
        };
        if (clip(x, endX - x, rect.left, rect.right) &&
            clip(y, endY - y, rect.top, rect.bottom))
            return true;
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
    for (const auto& seal : seals)
        if (!seal.stone)
            check({seal.x-62,seal.y,seal.x+62,seal.y+10});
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

void Level::Pendulum::Update(float deltaTime)
{
    constexpr float turn = 6.2831853f;
    phase = std::fmod(phase + turn * deltaTime / period, turn);
    angle = amplitude * std::sin(phase);
    // 칼날의 중심은 사슬이 연결된 축보다 아래에 있다.
    const float distance = length + (blade ? 21.0f : 0.0f);
    const float cx = x - std::sin(angle) * distance;
    const float cy = y + std::cos(angle) * distance;
    const float w = blade ? 63.0f : 29.0f;
    const float h = blade ? 20.0f : 29.0f;
    hit.area = {cx - w, cy - h, cx + w, cy + h};
}

void Level::UpdatePendulums(float deltaTime)
{
    for (auto& p : pendulums)
        p.Update(deltaTime);
}

const Level::Hazard* Level::HitPendulum(float x, float y, float halfWidth, float height) const
{
    for (const auto& p : pendulums)
    {
        const auto& a = p.hit.area;
        const float dx = x - (a.left + a.right) * 0.5f;
        const float dy = y - height * 0.5f - (a.top + a.bottom) * 0.5f;
        const float w = (a.right - a.left) * 0.5f;
        const float h = (a.bottom - a.top) * 0.5f;
        if (!p.blade)
        {
            const float u = std::max(0.0f, std::abs(dx) - halfWidth);
            const float v = std::max(0.0f, std::abs(dy) - height * 0.5f);
            if (u * u + v * v <= w * w)
                return &p.hit;
            continue;
        }
        // 회전한 칼날과 몸통의 네 축에 투영해 모두 겹칠 때만 맞는다.
        const float c = std::cos(p.angle), s = std::sin(p.angle);
        const float ac = std::abs(c), as = std::abs(s);
        if (std::abs(dx) <= halfWidth + w * ac + h * as &&
            std::abs(dy) <= height * 0.5f + w * as + h * ac &&
            std::abs(dx * c + dy * s) <= w + halfWidth * ac + height * 0.5f * as &&
            std::abs(dy * c - dx * s) <= h + halfWidth * as + height * 0.5f * ac)
            return &p.hit;
    }
    return nullptr;
}

const Level::Hazard* Level::FindHazardAt(float x, float y) const
{
    for (const Hazard& hazard : hazards)
    {
        const auto& a = hazard.area;
        if (x >= a.left && x < a.right && y >= a.top && y <= a.bottom)
            return &hazard;
    }
    return nullptr;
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

void Level::Pendulum::Draw(SpriteRenderer& renderer, const Texture& background) const
{
    // 원본 배경의 사슬과 추를 UV로 다시 사용한다. 먼저 고정된 그림 자리를 벽돌로 채운다.
    const float width = static_cast<float>(background.GetWidth());
    const float height = static_cast<float>(background.GetHeight());
    const auto uv = [&](float left, float top, float w, float h)
    {
        return UvRect{left / width, top / height, w / width, h / height};
    };
    const float head = y + length;
    if (blade)
    {
        renderer.Draw(background, x - 14, y, 28, 144, false, uv(x + 24, y, 28, 144));
        // 양쪽 아치 사이에 같은 높이의 기둥을 이어 붙인다.
        renderer.Draw(background, x - 80, 445, 48, 80, false, uv(1020, 445, 48, 80));
        renderer.Draw(background, x + 32, 445, 48, 80, true, uv(1020, 445, 48, 80));
        renderer.Draw(background, x - 32, 332, 64, 214, false, uv(1164, 332, 64, 214));
    }
    else
    {
        // 같은 x의 벽을 써서 좌우 등불의 밝기 변화를 유지한다.
        renderer.Draw(background, x - 12, y, 24, length - 44, true, uv(x - 36, y, 24, length - 44));
        renderer.Draw(background, x - 46, head - 44, 92, 96, false, uv(x - 46, head + 54, 92, 48));
    }

    // 각 조각의 중심과 그림을 모두 천장의 고정점 기준으로 회전한다.
    const float c = std::cos(angle), s = std::sin(angle);
    const auto part = [&](float u, float v, float w, float h)
    {
        const float dx = u + w * 0.5f, dy = v + h * 0.5f;
        renderer.Draw(background, x + c * dx - s * dy - w * 0.5f, y + s * dx + c * dy - h * 0.5f,
                      w, h, false, uv(x + u, y + v, w, h), angle);
    };
    part(-9, -2, 18, length - 12);
    if (blade)
    {
        // 초승달 외곽을 따라 좌우 날의 높이가 다른 부분을 잘라 그린다.
        part(-22, length - 20, 44, 69);
        for (int i = 0; i < 7; ++i)
        {
            constexpr float top[] = {1, 5, 7, 6, 3, -3, -12};
            constexpr float bottom[] = {47, 44, 40, 35, 28, 19, 6};
            const float offset = 22.0f + i * 8.0f;
            part(offset, length + top[i], 8, bottom[i] - top[i]);
            part(-offset - 8, length + top[i], 8, bottom[i] - top[i]);
        }
    }
    else
    {
        part(-27, length - 27, 54, 54);
        part(-39, length - 6, 78, 12);
        part(-6, length - 39, 12, 78);
    }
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
        for (const auto& ink : inkDecals)
        {
            const float w = std::abs(ink.width);
            if (ink.x + w < cameraX || ink.x > cameraX + screenWidth ||
                ink.y + ink.height < cameraY || ink.y > cameraY + screenHeight)
                continue;
            SpriteTint tint;
            tint.opacity = ink.opacity;
            spriteRenderer.Draw(inkTextures[ink.index], ink.x, ink.y, w, ink.height,
                                ink.width < 0, UvRect{}, 0.f, tint);
        }
        for (const auto& p : pendulums)
            p.Draw(spriteRenderer, backgroundTexture);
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
        SpriteTint danger;
        danger.g = danger.b = 0.1f;
        danger.fill = 1.0f;
        danger.opacity = 0.55f;
        for (const auto& p : pendulums)
        {
            const auto& a = p.hit.area;
            spriteRenderer.Draw(tileTexture, a.left, a.top, a.right - a.left, a.bottom - a.top,
                                false, inner, p.angle, danger);
        }
        for (const auto& h : hazards)
        {
            const auto& a = h.area;
            spriteRenderer.Draw(tileTexture, a.left, a.top, a.right - a.left, a.bottom - a.top,
                                false, inner, 0.0f, danger);
        }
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
