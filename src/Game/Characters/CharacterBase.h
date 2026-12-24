#pragma once

#include "Game/World/Level.h"  // Level::Overlap

struct ID3D11Device;
class SpriteRenderer;
class Texture;
struct UvRect;
struct SpriteTint;

// 주인공과 적이 모두 쓰는 것만 모은 부모 (위치·방향·충돌·중력·그리기).
// 입력, 쿠나이, 순찰처럼 한쪽만 쓰는 건 자식에 둔다.
class CharacterBase
{
public:
    // 캐릭터 그림 규격: 192×192 칸, 칸 안의 (96, 176)이 발.
    static constexpr float FrameSize = 192.0f;
    static constexpr float PivotX = 96.0f;
    static constexpr float PivotY = 176.0f;

    // 그릴 때 배율. 그림 기준 거리(손 위치, 칼 상자 등)에도 이 값을 곱한다.
    // 정수 배가 아니라서 선형 필터(SpriteRenderer::SetSmooth)로 그린다.
    static constexpr float Scale = 0.65f;
    static constexpr float DrawSize = FrameSize * Scale;   // 화면에 그리는 칸 크기
    static constexpr float DrawPivotX = PivotX * Scale;    // 그린 칸 안에서 발 중심의 x
    static constexpr float DrawPivotY = PivotY * Scale;

    CharacterBase() = default;

    // 텍스처 같은 그래픽 자원을 들고 있으므로 복사를 막는다.
    CharacterBase(const CharacterBase&) = delete;
    CharacterBase& operator=(const CharacterBase&) = delete;

    void SetFeetPosition(float x, float y)
    {
        feetX = x;
        feetY = y;
    }
    float GetFeetX() const { return feetX; }
    float GetFeetY() const { return feetY; }
    float GetCenterY() const { return feetY - bodyHeight * 0.5f; }  // 몸 가운데 높이
    float GetBodyHalfWidth() const { return bodyHalfWidth; }
    float GetBodyHeight() const { return bodyHeight; }
    bool IsFacingLeft() const { return facingLeft; }

    // 부딪힐 스테이지. 가리키기만 하고 소유하지 않는다. 없으면 벽 없이 움직인다.
    void SetLevel(const Level* newLevel) { level = newLevel; }

protected:
    // CharacterBase*로 지우지 않으므로 virtual 없이 protected.
    ~CharacterBase() = default;

    // assets\sprites\ 폴더의 그림 하나를 불러온다. 실패하면 로그를 찍고 false.
    static bool LoadSprite(Texture& texture, ID3D11Device* device, const wchar_t* fileName);

    // 시트의 한 칸을 지금 발 위치에 맞춰 그린다. 왼쪽을 보면 좌우를 뒤집는다.
    // rotation은 칸 가운데를 중심으로 돌리는 각도(라디안).
    void DrawFrame(SpriteRenderer& spriteRenderer, const SpriteTint& tint, const Texture& texture,
                   const UvRect& uv, float rotation = 0.0f) const;

    struct MoveResult
    {
        bool blockedX = false;  // 가로로 가다 벽에 막힘
        bool blockedY = false;  // 세로로 가다 바닥·천장에 막힘
    };
    // 스테이지와 부딪히며 (moveX, moveY)만큼 움직인다. 막히면 그 면에 딱 붙여 멈춘다.
    MoveResult MoveBy(float moveX, float moveY);
    bool OverlapsLevel() const;          // 지금 몸통 상자가 막힌 곳과 겹치는지
    Level::Overlap FindLevelOverlap() const;  // 겹친 곳들의 가장자리까지 (level이 있을 때만 부른다)
    bool TryStepUp(float obstacleTop);       // 낮은 턱이면 그 위로 올라서고 true
    bool IsOnGround() const;             // 발이 바닥에 닿아 있고 위로 뛰는 중이 아님
    void ApplyGravity(float deltaTime);  // 공중에 있으면 떨어뜨린다. 바닥·천장에 닿으면 세로 속도를 0으로

    float feetX = 0.0f;       // 발 중심의 세계 좌표
    float feetY = 0.0f;
    bool facingLeft = false;
    float velocityY = 0.0f;   // 픽셀/초, 아래가 +
    const Level* level = nullptr;

    // 충돌 상자 (발 기준, 몸통만). 캐릭터마다 달라서 자식이 생성자에서 정한다.
    float bodyHalfWidth = 16.0f * Scale;
    float bodyHeight = 96.0f * Scale;
};
