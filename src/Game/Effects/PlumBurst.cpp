#include "Game/Effects/PlumBurst.h"
#include <algorithm>
#include <cmath>
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    constexpr float Pi = 3.14159265f;

    // 표식 수별 크기 (0칸은 안 씀). 1 < 2 < 3, 3개는 확 크게.
    constexpr float CoreSize[4] = {0.0f, 90.0f, 130.0f, 190.0f};      // 하얀 가운데 지름
    constexpr float RingRadius[4] = {0.0f, 70.0f, 105.0f, 160.0f};    // 고리가 퍼지는 최대 반지름
    constexpr int StreakCount[4] = {0, 6, 10, 16};                    // 튀는 빛 줄기 수
    constexpr float StreakDistance[4] = {0.0f, 90.0f, 130.0f, 200.0f}; // 줄기가 날아가는 거리

    constexpr float CoreTime = 0.14f;   // 하얀 가운데가 꺼지는 시간
    constexpr float GlowTime = 0.35f;   // 진분홍 번짐이 사그라드는 시간
    constexpr float RingTime = 0.24f;   // 고리가 다 퍼지는 시간
    constexpr float SecondRingDelay = 0.05f;
    constexpr float TotalTime = 0.45f;  // 이 시간이 지나면 다 끝난다

    // 고리 그림은 반지름의 88% 자리에 선이 있다. 원하는 반지름이 나오게 그림 크기를 키운다.
    constexpr float RingLineRatio = 0.88f;

    // 색 (r, g, b). 모두 흰 그림을 이 색으로 칠해서 더한다.
    constexpr float CoreColor[3] = {1.0f, 0.95f, 0.97f};  // 거의 흰색
    constexpr float GlowColor[3] = {0.95f, 0.18f, 0.5f};  // 진분홍 (표식이 가득 찼을 때 색과 맞춤)
    constexpr float RingColor[3] = {1.0f, 0.6f, 0.8f};    // 연분홍
    constexpr float StreakColor[3] = {1.0f, 0.85f, 0.92f};

    float EaseOut(float p)  // 처음에 빠르고 끝에서 느려진다
    {
        const float remain = 1.0f - p;
        return 1.0f - remain * remain * remain;
    }

    SpriteTint MakeTint(const float color[3], float opacity)
    {
        SpriteTint tint;
        tint.r = color[0];
        tint.g = color[1];
        tint.b = color[2];
        tint.fill = 1.0f;
        tint.opacity = std::max(0.0f, std::min(opacity, 1.0f));
        return tint;
    }

    // (cx, cy)가 가운데가 되게 그린다. SpriteRenderer::Draw는 왼쪽 위를 받는다.
    void DrawCentered(SpriteRenderer& sr, const Texture& texture, float cx, float cy,
                      float width, float height, float rotation, const SpriteTint& tint)
    {
        sr.Draw(texture, cx - width * 0.5f, cy - height * 0.5f, width, height, false, UvRect{}, rotation, tint);
    }
}

bool PlumBurst::Initialize(ID3D11Device* device)
{
    const std::wstring folder = GetExecutableDirectory() + L"assets\\sprites\\";
    return glowTexture.Load(device, folder + L"fx_glow.png") &&
           ringTexture.Load(device, folder + L"fx_ring.png") &&
           streakTexture.Load(device, folder + L"fx_streak.png");
}

void PlumBurst::Spawn(float newX, float newY, int markCount)
{
    active = true;
    time = 0.0f;
    x = newX;
    y = newY;
    level = std::max(1, std::min(markCount, 3));

    // 줄기는 고르게 나눈 방향에 조금씩 흔들림을 줘서, 빈틈 없이 사방으로 튀되 기계적으로 보이지 않게 한다.
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    streakCount = StreakCount[level];
    const float start = unit(random) * 2.0f * Pi;
    for (int i = 0; i < streakCount; ++i)
    {
        Streak& s = streaks[i];
        s.angle = start + (i + (unit(random) - 0.5f) * 0.6f) * 2.0f * Pi / streakCount;
        s.distance = StreakDistance[level] * (0.6f + 0.6f * unit(random));
        s.length = 30.0f + 20.0f * level * unit(random) + 10.0f * level;
        s.life = 0.18f + 0.12f * unit(random);
        s.delay = 0.03f * unit(random);
    }
}

void PlumBurst::Update(float deltaTime)
{
    if (!active)
    {
        return;
    }
    time += deltaTime;
    if (time >= TotalTime)
    {
        active = false;
    }
}

void PlumBurst::Draw(SpriteRenderer& sr) const
{
    if (!active)
    {
        return;
    }

    // 빛은 더하기로 그려야 겹칠수록 밝아지고 어두운 배경에서 빛나 보인다.
    sr.SetAdditive(true);

    // 1. 진분홍 번짐: 크게 퍼지며 사그라든다.
    {
        const float p = std::min(time / GlowTime, 1.0f);
        const float size = CoreSize[level] * (2.0f + 0.8f * EaseOut(p));
        DrawCentered(sr, glowTexture, x, y, size, size, 0.0f, MakeTint(GlowColor, 0.9f * (1.0f - p)));
    }

    // 2. 빛 고리: 빠르게 퍼지면서 옅어진다. 표식 2개부터 조금 늦게 작은 고리가 하나 더.
    const int ringCount = level >= 2 ? 2 : 1;
    for (int ring = 0; ring < ringCount; ++ring)
    {
        const float delay = ring * SecondRingDelay;
        const float p = (time - delay) / RingTime;
        if (p < 0.0f || p >= 1.0f)
        {
            continue;
        }
        const float radius = RingRadius[level] * (ring == 0 ? 1.0f : 0.6f) * (0.15f + 0.85f * EaseOut(p));
        const float size = radius * 2.0f / RingLineRatio;
        DrawCentered(sr, ringTexture, x, y, size, size, 0.0f, MakeTint(RingColor, 1.0f - p));
    }

    // 3. 빛 줄기: 가운데 근처에서 튀어 나가며 짧아지고 옅어진다.
    for (int i = 0; i < streakCount; ++i)
    {
        const Streak& s = streaks[i];
        const float p = (time - s.delay) / s.life;
        if (p < 0.0f || p >= 1.0f)
        {
            continue;
        }
        const float travelled = CoreSize[level] * 0.2f + s.distance * EaseOut(p);
        const float length = s.length * (1.0f - 0.7f * p);
        const float cx = x + std::cos(s.angle) * travelled;
        const float cy = y + std::sin(s.angle) * travelled;
        // 줄기 그림은 가로로 누워 있으므로, 날아가는 방향만큼 돌린다.
        DrawCentered(sr, streakTexture, cx, cy, length, length * 0.25f, s.angle, MakeTint(StreakColor, 1.0f - p));
    }

    // 4. 하얀 가운데: 맨 위에 두 번 겹쳐 그려 하얗게 달아오른 느낌을 낸다.
    if (time < CoreTime)
    {
        const float p = time / CoreTime;
        const float size = CoreSize[level] * (1.1f - 0.6f * p);
        const SpriteTint tint = MakeTint(CoreColor, 1.0f - p * p);
        DrawCentered(sr, glowTexture, x, y, size, size, 0.0f, tint);
        DrawCentered(sr, glowTexture, x, y, size * 0.55f, size * 0.55f, 0.0f, tint);
    }

    sr.SetAdditive(false);
}
