#pragma once
#include <d3d11.h>
#include "SpriteAnimation.h"
#include "Texture.h"

class Input;
class SpriteRenderer;

// 주인공. 발 위치, 바라보는 방향, 지금 동작을 들고 있다.
// 입력을 받아 움직이고, 지금 동작에 맞는 스프라이트 프레임을 그린다.
class Player
{
public:
    Player() = default;

    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    // 스프라이트 시트를 불러온다. 실패하면 false.
    bool Initialize(ID3D11Device* device);

    // worldWidth: 발이 나갈 수 없는 오른쪽 끝 (픽셀)
    void Update(const Input& input, float deltaTime, float worldWidth);
    void Draw(SpriteRenderer& spriteRenderer) const;

    void SetFeetPosition(float x, float y)
    {
        feetX = x;
        feetY = y;
    }

private:
    // 동작이 늘어나면(던지기, 돌진 등) 여기에 추가한다.
    enum class State
    {
        Idle,
        Run,
    };

    void ChangeState(State newState);

    Texture idleTexture;
    Texture runTexture;
    SpriteAnimation idleAnimation{4, 0.2f};   // PLAN.md "1. 대기"
    SpriteAnimation runAnimation{8, 0.08f};   // PLAN.md "2. 달리기"

    State state = State::Idle;
    float feetX = 0.0f;
    float feetY = 0.0f;
    bool facingLeft = false;
};
