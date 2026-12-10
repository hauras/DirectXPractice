#include "Game/Kunai.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "Core/Paths.h"
#include "Game/Enemy.h"
#include "Game/Level.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    constexpr float Speed = 1400.0f;  // 초당 이동 픽셀

    // 스프라이트 규격: 48x16, 오른쪽을 향함, 기준점은 가운데 (PLAN.md "게임용 스프라이트 규격")
    constexpr float SpriteWidth = 48.0f;
    constexpr float SpriteHeight = 16.0f;
    constexpr float TrailLife = 0.06f;
    constexpr float TrailMaxLength = Speed * TrailLife;
    constexpr float TrailHeight = 9.0f;
    constexpr float TrailAnchor = 12.0f;  // 쿠나이 중심에서 손잡이 쪽

    constexpr float TipDistance = 24.0f;  // 가운데에서 칼끝까지 거리
    constexpr float StickDepth = 6.0f;    // 박힐 때 칼끝이 벽 안으로 들어가는 깊이
    constexpr float SampleStep = 2.0f;    // 칼끝이 지나는 선을 이 간격으로 검사한다

    int TileIndex(float value)
    {
        return static_cast<int>(std::floor(value / Level::TileSize));
    }
}

bool Kunai::Initialize(ID3D11Device* device)
{
    if (!texture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\kunai.png"))
    {
        fputs("[Kunai] Failed to load kunai.png.\n", stderr);
        return false;
    }
    return trailTexture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\dash_streak.png");
}

void Kunai::Throw(float startX, float startY, float newDirectionX, float newDirectionY)
{
    // 방향 벡터를 길이 1로 만든다(정규화). 그래야 대각선도 수평과 같은 속도로 난다.
    const float length = std::sqrt(newDirectionX * newDirectionX + newDirectionY * newDirectionY);
    if (length <= 0.0f)
    {
        return;
    }
    directionX = newDirectionX / length;
    directionY = newDirectionY / length;

    // 그림은 오른쪽을 향하므로, 방향 벡터의 각도만큼 돌려서 그린다.
    rotation = std::atan2(directionY, directionX);

    x = startX;
    y = startY;
    launchX = startX;
    launchY = startY;
    trailLength = 0.0f;
    trailTimeRemaining = 0.0f;
    normalX = 0.0f;
    normalY = 0.0f;
    stuckEnemy = nullptr;  // 새로 던지면 예전에 박혔던 적은 잊는다
    state = State::Flying;
}

void Kunai::Remove()
{
    state = State::None;
    stuckEnemy = nullptr;
}

void Kunai::Stop()
{
    // 박힌 것과 똑같이 더는 움직이지 않게 한다. 붙은 면은 없다.
    if (state == State::Flying)
    {
        state = State::Stuck;
        normalX = 0.0f;
        normalY = 0.0f;
        surfaceX = x;
        surfaceY = y;
    }
}

void Kunai::Update(float deltaTime, const Level& level, EnemyList& enemies)
{
    if (state != State::Flying)
    {
        trailTimeRemaining = std::max(0.0f, trailTimeRemaining - deltaTime);
    }

    if (state == State::StuckEnemy)
    {
        x = stuckEnemy->GetFeetX() + stickOffsetX;
        y = stuckEnemy->GetFeetY() + stickOffsetY;
        return;
    }
    if (state != State::Flying)
    {
        return;
    }

    const float distance = Speed * deltaTime;
    const float tipX = x + directionX * TipDistance;
    const float tipY = y + directionY * TipDistance;

    // 던진 순간 칼끝이 이미 벽 안이면(벽에 붙어서 던짐) 그 자리에 박힌다.
    if (level.IsSolidAt(tipX, tipY))
    {
        // 날아온 방향의 반대쪽을 면으로 본다. 더 크게 움직인 축을 고른다.
        if (std::fabs(directionX) >= std::fabs(directionY))
        {
            normalX = directionX > 0.0f ? -1.0f : 1.0f;
            normalY = 0.0f;
        }
        else
        {
            normalX = 0.0f;
            normalY = directionY > 0.0f ? -1.0f : 1.0f;
        }
        surfaceX = tipX;
        surfaceY = tipY;
        state = State::Stuck;
        return;
    }

    // 빠른 물체는 한 프레임에 칸을 건너뛸 수 있으므로, 도착점만 보지 않고
    // 칼끝이 지나는 선을 짧은 간격으로 따라가며 막힌 칸에 처음 들어가는 곳을 찾는다.
    const int steps = std::max(1, static_cast<int>(std::ceil(distance / SampleStep)));
    float previousX = tipX;
    float previousY = tipY;
    for (int i = 1; i <= steps; ++i)
    {
        const float travelled = distance * static_cast<float>(i) / static_cast<float>(steps);
        const float sampleX = tipX + directionX * travelled;
        const float sampleY = tipY + directionY * travelled;

        // 칼끝 점이 어느 적의 몸 상자 안에 들어갔는지 본다. 점 = 크기가 0인 사각형.
        for (const std::unique_ptr<Enemy>& enemy : enemies)
        {
            if (!enemy->Overlaps(sampleX, sampleY, sampleX, sampleY))
            {
                continue;
            }
            x = sampleX + directionX * (StickDepth - TipDistance);
            y = sampleY + directionY * (StickDepth - TipDistance);
            UpdateTrailEnd();
            stuckEnemy = enemy.get();
            stickOffsetX = x - stuckEnemy->GetFeetX();
            stickOffsetY = y - stuckEnemy->GetFeetY();
            state = State::StuckEnemy;
            enemy->AddMark();  // 박힐 때마다 매화 표식이 하나 쌓인다 (최대 3)
            return;
        }
        if (!level.IsSolidAt(sampleX, sampleY))
        {
            previousX = sampleX;
            previousY = sampleY;
            continue;
        }

        // 바로 전 점(빈칸)과 지금 점(막힌 칸)의 칸 번호를 비교해서 어느 면으로 들어갔는지 정한다.
        const int previousColumn = TileIndex(previousX);
        const int previousRow = TileIndex(previousY);
        const int hitColumn = TileIndex(sampleX);
        const int hitRow = TileIndex(sampleY);

        bool horizontalFace;  // true면 바닥·천장(가로 면), false면 벽(세로 면)
        if (hitRow != previousRow && hitColumn == previousColumn)
        {
            horizontalFace = true;
        }
        else if (hitColumn != previousColumn && hitRow == previousRow)
        {
            horizontalFace = false;
        }
        else
        {
            // 모서리를 대각선으로 지남: 세로로만 움직였을 때 막히는지 보고 정한다.
            horizontalFace = level.IsSolidTile(previousColumn, hitRow);
        }

        if (horizontalFace)
        {
            normalX = 0.0f;
            normalY = directionY > 0.0f ? -1.0f : 1.0f;
            // 위에서 떨어지면 그 칸의 윗변, 아래에서 올라가면 아랫변이 면이다.
            surfaceY = static_cast<float>(directionY > 0.0f ? hitRow : hitRow + 1) * Level::TileSize;
            surfaceX = previousX + directionX * ((surfaceY - previousY) / directionY);
        }
        else
        {
            normalX = directionX > 0.0f ? -1.0f : 1.0f;
            normalY = 0.0f;
            surfaceX = static_cast<float>(directionX > 0.0f ? hitColumn : hitColumn + 1) * Level::TileSize;
            surfaceY = previousY + directionY * ((surfaceX - previousX) / directionX);
        }

        // 칼끝이 면에서 StickDepth만큼 들어간 자리에 박는다.
        x = surfaceX + directionX * (StickDepth - TipDistance);
        y = surfaceY + directionY * (StickDepth - TipDistance);
        UpdateTrailEnd();
        state = State::Stuck;
        return;
    }

    // 속도 = 방향 × 빠르기. 이번 프레임에 움직일 거리는 속도 × 시간이다.
    x += directionX * distance;
    y += directionY * distance;
    UpdateTrailEnd();
}

void Kunai::ForgetEnemy(const Enemy* enemy)
{
    if (state == State::StuckEnemy && stuckEnemy == enemy)
    {
        Remove();
    }
}

void Kunai::UpdateTrailEnd()
{
    const float travelled = (x - launchX) * directionX + (y - launchY) * directionY;
    trailLength = std::max(0.0f, std::min(travelled, TrailMaxLength));
    trailEndX = x - directionX * TrailAnchor;
    trailEndY = y - directionY * TrailAnchor;
    trailTimeRemaining = TrailLife;
}

void Kunai::Draw(SpriteRenderer& spriteRenderer) const
{
    if (trailLength > 0.0f && trailTimeRemaining > 0.0f)
    {
        const float centerX = trailEndX - directionX * trailLength * 0.5f;
        const float centerY = trailEndY - directionY * trailLength * 0.5f;
        const float opacity = 0.65f * trailTimeRemaining / TrailLife;
        const SpriteTint tint{0.95f, 0.52f, 0.88f, 0.7f, opacity};
        spriteRenderer.Draw(trailTexture, centerX - trailLength * 0.5f, centerY - TrailHeight * 0.5f,
                            trailLength, TrailHeight, false, UvRect{}, rotation, tint);
    }

    if (state == State::None)
    {
        return;
    }

    // 기준점이 가운데이므로 왼쪽 위 = 가운데 - 크기의 절반.
    spriteRenderer.Draw(texture,
                        std::round(x - SpriteWidth * 0.5f), std::round(y - SpriteHeight * 0.5f),
                        SpriteWidth, SpriteHeight,
                        false, UvRect{}, rotation);
}
