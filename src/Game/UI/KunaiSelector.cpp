#include "Game/UI/KunaiSelector.h"
#include <algorithm>
#include <cmath>
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    // 칸 자리: 화면 왼쪽 아래에서 이만큼 떨어진 곳부터 오른쪽으로 늘어선다.
    constexpr float MarginX = 24.0f;
    constexpr float MarginBottom = 24.0f;
    constexpr float SlotSize = 64.0f;
    constexpr float SlotGap = 10.0f;
    constexpr float Border = 3.0f;
    constexpr int SlotCount = KunaiKindCount;  // KunaiKind 순서대로. 종류가 늘면 칸도 저절로 늘어난다

    // 쿠나이 그림(48×16)을 칸 안에 비스듬히(오른쪽 위를 향하게) 키워서 그린다.
    constexpr float IconWidth = 48.0f * 1.15f;
    constexpr float IconHeight = 16.0f * 1.15f;
    constexpr float IconAngle = -0.785f;  // -45도

    // 고른 칸이 바뀌면 톡 커졌다가 돌아온다.
    constexpr float PopTime = 0.12f;
    constexpr float PopScale = 0.15f;  // 처음에 이만큼 더 크다

    // 색 (r, g, b)
    constexpr float BackColor[3] = {0.10f, 0.05f, 0.12f};      // 칸 바탕 (스태미나 바 빈 칸과 같은 색)
    constexpr float SelectedBack[3] = {0.22f, 0.10f, 0.24f};   // 고른 칸 바탕은 조금 밝게
    constexpr float BorderColor[3] = {0.35f, 0.25f, 0.42f};    // 안 고른 칸 테두리
    constexpr float SelectedBorder[3] = {0.93f, 0.36f, 0.60f}; // 고른 칸 테두리 (매화 분홍)
    constexpr float NotReadyColor[3] = {0.25f, 0.22f, 0.28f};  // 스태미나가 모자란 쿠나이 그림

    constexpr float UnselectedOpacity = 0.5f;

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

bool KunaiSelector::Initialize(ID3D11Device* device)
{
    return whiteTexture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\ui_white.png");
}

void KunaiSelector::Update(float deltaTime, KunaiKind newSelected, float newStamina)
{
    if (newSelected != selected)
    {
        selected = newSelected;
        popTime = PopTime;
    }
    stamina = newStamina;
    popTime = std::max(0.0f, popTime - deltaTime);
}

void KunaiSelector::Draw(SpriteRenderer& sr, const KunaiResources& kunaiResources, float screenHeight) const
{
    for (int i = 0; i < SlotCount; ++i)
    {
        const KunaiKind kind = static_cast<KunaiKind>(i);
        const bool isSelected = kind == selected;
        const bool ready = stamina >= GetKunaiInfo(kind).cost;  // 칸마다 자기 비용으로
        const float opacity = isSelected ? 1.0f : UnselectedOpacity;

        // 고른 칸은 바뀐 순간 가운데를 기준으로 톡 커진다.
        const float scale = isSelected ? 1.0f + PopScale * (popTime / PopTime) : 1.0f;
        const float size = std::round(SlotSize * scale);
        const float centerX = MarginX + SlotSize * 0.5f + static_cast<float>(i) * (SlotSize + SlotGap);
        const float centerY = screenHeight - MarginBottom - SlotSize * 0.5f;
        const float left = std::round(centerX - size * 0.5f);
        const float top = std::round(centerY - size * 0.5f);

        // 1. 테두리 (칸 전체를 테두리 색으로 칠하고, 그 안을 바탕색으로 덮는다)
        sr.Draw(whiteTexture, left, top, size, size, false, UvRect{}, 0.0f,
                Solid(isSelected ? SelectedBorder : BorderColor, opacity));
        sr.Draw(whiteTexture, left + Border, top + Border, size - Border * 2.0f, size - Border * 2.0f,
                false, UvRect{}, 0.0f, Solid(isSelected ? SelectedBack : BackColor, opacity));

        // 2. 쿠나이 그림. 가운데를 축으로 돌아가므로 칸 가운데에 놓고 돌린다.
        const Texture& icon = kind == KunaiKind::Explosive ? kunaiResources.explosive
                            : kind == KunaiKind::Piercing  ? kunaiResources.piercing
                                                           : kunaiResources.normal;
        SpriteTint tint = ready ? SpriteTint{} : Solid(NotReadyColor);
        tint.opacity = opacity;
        const float iconWidth = IconWidth * scale;
        const float iconHeight = IconHeight * scale;
        sr.Draw(icon, std::round(centerX - iconWidth * 0.5f), std::round(centerY - iconHeight * 0.5f),
                iconWidth, iconHeight, false, UvRect{}, IconAngle, tint);
    }
}
