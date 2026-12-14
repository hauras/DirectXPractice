#pragma once
#include <d3d11.h>
#include <random>
#include <vector>
#include "Graphics/SpriteRenderer.h"
#include "Graphics/Texture.h"

// 돌진 연출: 잔상, 빛줄기, 매화 꽃잎.
// 돌진이 시작·이동·도착할 때 Player가 알려 주면, 남은 시간이 다할 때까지 알아서 흐려지고 사라진다.
// 좌표는 모두 캐릭터의 발 위치 기준이다.
class DashEffects
{
public:
    DashEffects() = default;

    DashEffects(const DashEffects&) = delete;
    DashEffects& operator=(const DashEffects&) = delete;

    bool Initialize(ID3D11Device* device);

    void OnDashStart(float feetX, float feetY);
    // 이번 프레임에 (fromX, fromY)에서 (toX, toY)로 움직였다. 지나간 길에 잔상과 꽃잎을 남긴다.
    // uv, flipX, rotation은 지금 그리는 돌진 프레임 그대로 잔상에 쓴다.
    void OnDashMove(float fromX, float fromY, float toX, float toY,
                    bool flipX, const UvRect& uv, float rotation);
    void OnDashArrive(float feetX, float feetY, bool foxfire = false);

    // 회피: 지금 자리에 흰 잔상 하나를 찍는다. 회피하는 동안 Player가 일정 시간마다 부른다.
    void SpawnDodgeGhost(float feetX, float feetY, bool flipX, const UvRect& uv);
    // 완벽 회피: 크고 밝은 흰 잔상 하나 + 매화 꽃잎이 사방으로 터진다.
    void OnPerfectDodge(float feetX, float feetY, bool flipX, const UvRect& uv);

    void Update(float deltaTime);

    // 캐릭터 뒤에 그릴 것 (빛줄기, 잔상). 잔상은 캐릭터 돌진 그림을 쓴다.
    void DrawBehind(SpriteRenderer& spriteRenderer, const Texture& dashTexture) const;
    // 캐릭터 앞에 그릴 것 (꽃잎)
    void DrawFront(SpriteRenderer& spriteRenderer) const;

private:
    struct Ghost
    {
        float feetX, feetY;
        bool flipX;
        UvRect uv;
        float rotation;
        float age;
        // 돌진 잔상은 연보라, 회피 잔상은 흰색. 색·수명·처음 투명도·크기를 잔상마다 따로 갖는다.
        SpriteTint color;
        float life;
        float opacity;
        float scale;
    };
    void BurstPetals(float feetX, float feetY);  // 몸 가운데에서 꽃잎이 사방으로 한 번 터진다

    struct Petal
    {
        float x, y;            // 가운데
        float velocityX, velocityY;
        float rotation, spin;  // 각도, 초당 회전량
        int frame;             // petal.png의 몇 번째 꽃잎인지
        float age, life;
    };

    struct Streak
    {
        bool foxfire = false;
        bool active = false;
        bool finished = false; // 도착해서 사라지는 중인지
        float startX = 0.0f, startY = 0.0f;
        float endX = 0.0f, endY = 0.0f;
        float age = 0.0f;
    };

    void SpawnPetal(float x, float y, float velocityX, float velocityY);
    float Random(float low, float high);

    Texture petalTexture;
    Texture streakTexture;

    std::vector<Ghost> ghosts;
    std::vector<Petal> petals;
    Streak streak;

    float distanceSinceGhost = 0.0f;  // 마지막 잔상 뒤로 지나온 거리
    float distanceSincePetal = 0.0f;

    std::mt19937 random{12345};
};
