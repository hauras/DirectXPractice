#pragma once

#include "Game/Level.h"  // Level::Overlap

struct ID3D11Device;
class SpriteRenderer;
class Texture;
struct UvRect;

// 주인공과 적이 모두 가지는 것만 모아 둔 부모 클래스.
// "모든 캐릭터가 진짜로 다 쓰는 것"만 넣는다. 입력, 쿠나이, 순찰 같은 건 자식에 둔다.
// 앞으로 옮겨 올 것: 체력·피격 (피격 단계)
class CharacterBase
{
public:
    // 캐릭터 스프라이트 규격 (PLAN.md "게임용 스프라이트 규격").
    // 모든 캐릭터 그림은 192×192 칸이고, 칸 안의 (96, 176)이 발 위치다.
    // 잔상처럼 캐릭터 그림을 따로 그리는 곳도 쓰도록 public에 둔다.
    static constexpr float FrameSize = 192.0f;
    static constexpr float PivotX = 96.0f;   // 칸 안에서 발 중심의 x
    static constexpr float PivotY = 176.0f;  // 칸 안에서 발바닥의 y

    // 화면에 그릴 때 크기 배율. 그림은 192칸 그대로 두고 그릴 때만 줄인다 (주인공·적 모두).
    // 1이면 주인공이 문(84px)보다 커서 줄였다. 0.75도 방 B 오른쪽 발판 사이(106px)에 머리가 닿아 0.65로 (2026-12-11). 그림에 맞춘 거리
    // (손 위치, 칼 상자, 표식 높이 등)는 각 파일에서 이 값을 곱해 쓴다.
    // 0.65처럼 정수 배가 아니면 선형 필터(SpriteRenderer::SetSmooth)로 그린다.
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
    float GetBodyHalfWidth() const { return bodyHalfWidth; }
    float GetBodyHeight() const { return bodyHeight; }
    bool IsFacingLeft() const { return facingLeft; }

    // 부딪힐 스테이지. 가리키기만 하고 소유하지 않는다. 없으면 벽 없이 움직인다.
    void SetLevel(const Level* newLevel) { level = newLevel; }

protected:
    // CharacterBase*로 지우는 일은 없게 한다. 그래서 virtual 없이 protected로 둔다.
    // (적을 CharacterBase* 목록으로 묶게 되면 그때 public virtual로 바꾼다)
    ~CharacterBase() = default;

    // assets\sprites\ 폴더의 그림 하나를 불러온다. 실패하면 로그를 찍고 false.
    // 캐릭터 값을 쓰지 않으므로 static. 여러 장은 Initialize에서 &&로 이어 부른다.
    static bool LoadSprite(Texture& texture, ID3D11Device* device, const wchar_t* fileName);

    // 시트의 한 칸을 지금 발 위치에 맞춰 그린다. 왼쪽을 보면 좌우를 뒤집는다.
    // rotation은 칸 가운데를 중심으로 돌리는 각도(라디안).
    void DrawFrame(SpriteRenderer& spriteRenderer, const Texture& texture,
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

    // 자식 클래스가 직접 읽고 바꾸므로 protected.
    float feetX = 0.0f;       // 발 중심의 세계 좌표 (스프라이트 기준점 (96, 176)에 해당)
    float feetY = 0.0f;
    bool facingLeft = false;  // 그림은 모두 오른쪽을 보므로, 왼쪽을 보면 좌우를 뒤집어 그린다
    float velocityY = 0.0f;   // 세로 속도 (초당 픽셀, 아래가 +)
    const Level* level = nullptr;

    // 충돌 상자 (발 기준). 그림(192칸)이 아니라 몸통만 감싸는 작은 상자다.
    // 캐릭터마다 몸 크기가 달라서 상수가 아니라 멤버로 두고, 자식이 생성자에서 정한다.
    float bodyHalfWidth = 16.0f * Scale;  // 발 중심에서 몸통 옆면까지 (그림 기준 16)
    float bodyHeight = 96.0f * Scale;     // 발바닥에서 머리 위까지 (그림 기준 96)
};
