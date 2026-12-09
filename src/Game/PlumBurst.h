#pragma once
#include <d3d11.h>
#include <random>
#include "Graphics/Texture.h"

class SpriteRenderer;

// 매화 표식이 터지는 빛 이펙트. 그림 시트 대신 코드로 빛을 겹쳐 그린다.
//   1. 하얗게 달아오른 가운데가 번쩍 → 작아지며 꺼진다
//   2. 진분홍 빛이 넓게 번졌다가 사그라든다
//   3. 빛 고리가 빠르게 퍼진다 (표식 2개부터 고리 하나 더)
//   4. 가는 빛 줄기가 사방으로 튄다
// 표식 수(1·2·3)가 많을수록 크고, 줄기가 많다.
// 주인공보다 나중에 그려야 가려지지 않으므로 main이 따로 갖고 그린다.
class PlumBurst
{
public:
    bool Initialize(ID3D11Device* device);  // 빛 그림(원·고리·줄기)을 불러온다
    void Spawn(float x, float y, int markCount);  // (x, y) = 터지는 가운데
    void Update(float deltaTime);
    void Draw(SpriteRenderer& spriteRenderer) const;

private:
    static constexpr int MaxStreaks = 16;

    struct Streak
    {
        float angle = 0.0f;     // 날아가는 방향 (라디안)
        float distance = 0.0f;  // 끝까지 날아가는 거리
        float length = 0.0f;    // 처음 길이
        float life = 0.0f;      // 사라지기까지 시간
        float delay = 0.0f;     // 터진 뒤 이만큼 있다가 튄다
    };

    Texture glowTexture;    // 가운데가 진하고 가장자리로 갈수록 투명한 원
    Texture ringTexture;    // 가는 고리
    Texture streakTexture;  // 양 끝이 뾰족한 가로 줄기

    bool active = false;
    float time = 0.0f;  // 터진 뒤 흐른 시간
    float x = 0.0f;
    float y = 0.0f;
    int level = 1;      // 터진 표식 수 (1~3)
    Streak streaks[MaxStreaks];
    int streakCount = 0;
    std::mt19937 random{1592};
};
