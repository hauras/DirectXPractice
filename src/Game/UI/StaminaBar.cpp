#include "Game/UI/StaminaBar.h"
#include <algorithm>
#include <cmath>
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    // 화면에서 틀을 둘 자리 (왼쪽 위)
    constexpr float BarX = 24.0f;
    constexpr float BarY = 20.0f;
    constexpr float FrameWidth = 500.0f;
    constexpr float FrameHeight = 50.0f;

    // 틀 그림 안쪽의 빈 칸 (틀 기준 픽셀). 이 칸을 값만큼 채운다.
    constexpr float SlotLeft = 52.0f;
    constexpr float SlotTop = 15.0f;
    constexpr float SlotWidth = 415.0f;   // 52 ~ 466
    constexpr float SlotHeight = 20.0f;   // 15 ~ 34

    // 색 (r, g, b)
    constexpr float BackColor[3] = {0.10f, 0.05f, 0.12f};   // 빈 칸 바탕 (어두운 자주)
    constexpr float FillColor[3] = {0.93f, 0.36f, 0.60f};   // 매화 분홍
    constexpr float ShineColor[3] = {1.0f, 0.70f, 0.83f};   // 위쪽 밝은 줄 (입체감)
    constexpr float DrainColor[3] = {1.0f, 0.92f, 0.95f};   // 방금 쓴 만큼 남겨 보여 주는 부분

    constexpr float DrainDelayTime = 0.35f;     // 쓴 뒤 이만큼 있다가
    constexpr float DrainSpeed = 80.0f;         // 초당 이만큼씩 따라 내려간다
    constexpr float GainFlashTime = 0.12f;      // 채워질 때 번쩍
    constexpr float FullPulsePerSecond = 1.5f;  // 가득 차면 1초에 1.5번 맥박
    constexpr float Pi = 3.14159265f;

    SpriteTint Solid(const float color[3], float opacity = 1.0f)
    {
        SpriteTint tint;
        tint.r = color[0];
        tint.g = color[1];
        tint.b = color[2];
        tint.fill = 1.0f;
        tint.opacity = opacity;
        return tint;
    }
}

bool StaminaBar::Initialize(ID3D11Device* device)
{
    const std::wstring folder = GetExecutableDirectory() + L"assets\\sprites\\";
    return frameTexture.Load(device, folder + L"stamina_bar_frame.png") &&
           whiteTexture.Load(device, folder + L"ui_white.png");
}

void StaminaBar::Add(float amount)
{
    if (amount <= 0.0f || value >= MaxValue)
    {
        return;
    }
    value = std::min(MaxValue, value + amount);
    shownValue = std::max(shownValue, value);
    gainFlashTime = GainFlashTime;
}

bool StaminaBar::TrySpend(float amount)
{
    if (value < amount)
    {
        return false;
    }
    value -= amount;
    drainDelay = DrainDelayTime;  // shownValue는 잠깐 그대로 두었다가 따라 내려간다
    return true;
}

void StaminaBar::Update(float deltaTime)
{
    gainFlashTime = std::max(0.0f, gainFlashTime - deltaTime);
    fullPulseTime = value >= MaxValue ? fullPulseTime + deltaTime : 0.0f;

    if (shownValue > value)
    {
        if (drainDelay > 0.0f)
        {
            drainDelay -= deltaTime;
        }
        else
        {
            shownValue = std::max(value, shownValue - DrainSpeed * deltaTime);
        }
    }
}

void StaminaBar::Draw(SpriteRenderer& sr) const
{
    const float slotX = BarX + SlotLeft;
    const float slotY = BarY + SlotTop;

    // 1. 빈 칸 바탕
    sr.Draw(whiteTexture, slotX, slotY, SlotWidth, SlotHeight, false, UvRect{}, 0.0f, Solid(BackColor));

    // 2. 방금 쓴 만큼 (밝은 색으로 잠깐 남는다)
    const float shownWidth = std::round(SlotWidth * shownValue / MaxValue);
    if (shownWidth > 0.0f)
    {
        sr.Draw(whiteTexture, slotX, slotY, shownWidth, SlotHeight, false, UvRect{}, 0.0f, Solid(DrainColor, 0.8f));
    }

    // 3. 지금 값. 채워진 순간과 가득 찬 동안은 밝게 맥박친다.
    const float fillWidth = std::round(SlotWidth * value / MaxValue);
    if (fillWidth > 0.0f)
    {
        float glow = gainFlashTime / GainFlashTime;  // 0 ~ 1
        if (value >= MaxValue)
        {
            glow = std::max(glow, 0.25f + 0.25f * std::sin(fullPulseTime * FullPulsePerSecond * 2.0f * Pi));
        }
        float color[3];
        for (int i = 0; i < 3; ++i)
        {
            color[i] = FillColor[i] + (1.0f - FillColor[i]) * glow;  // 흰색 쪽으로 섞는다
        }
        sr.Draw(whiteTexture, slotX, slotY, fillWidth, SlotHeight, false, UvRect{}, 0.0f, Solid(color));
        // 위쪽 1/4에 밝은 줄을 그어 둥글게 보이게 한다.
        sr.Draw(whiteTexture, slotX, slotY + 2.0f, fillWidth, 4.0f, false, UvRect{}, 0.0f, Solid(ShineColor, 0.7f));
    }

    // 4. 틀은 맨 위에 (게이지 끝이 틀 안으로 깔끔하게 들어가 보이게)
    sr.Draw(frameTexture, BarX, BarY, FrameWidth, FrameHeight);
}
