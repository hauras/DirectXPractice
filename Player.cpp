#include "Player.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Input.h"
#include "Paths.h"
#include "SpriteRenderer.h"

namespace
{
    constexpr float MoveSpeed = 240.0f;  // 초당 이동 픽셀

    // 스프라이트 규격 (PLAN.md "게임용 스프라이트 규격")
    constexpr float FrameSize = 192.0f;
    constexpr float PivotX = 96.0f;   // 칸 안에서 발 중심의 x
    constexpr float PivotY = 176.0f;  // 칸 안에서 발바닥의 y

    bool LoadSprite(Texture& texture, ID3D11Device* device, const wchar_t* fileName)
    {
        if (!texture.Load(device, GetExecutableDirectory() + L"assets\\sprites\\" + fileName))
        {
            fprintf(stderr, "[Player] Failed to load %ls.\n", fileName);
            return false;
        }
        return true;
    }
}

bool Player::Initialize(ID3D11Device* device)
{
    return LoadSprite(idleTexture, device, L"hero_idle.png") &&
           LoadSprite(runTexture, device, L"hero_run.png");
}

void Player::Update(const Input& input, float deltaTime, float worldWidth)
{
    float moveDirection = 0.0f;
    if (input.IsDown(VK_LEFT) || input.IsDown('A'))
    {
        moveDirection -= 1.0f;
    }
    if (input.IsDown(VK_RIGHT) || input.IsDown('D'))
    {
        moveDirection += 1.0f;
    }

    if (moveDirection < 0.0f)
    {
        facingLeft = true;
    }
    else if (moveDirection > 0.0f)
    {
        facingLeft = false;
    }

    feetX += moveDirection * MoveSpeed * deltaTime;
    // 발이 화면 밖으로 나가지 않게 막는다.
    feetX = std::max(0.0f, std::min(feetX, worldWidth));

    ChangeState(moveDirection != 0.0f ? State::Run : State::Idle);

    switch (state)
    {
    case State::Idle:
        idleAnimation.Update(deltaTime);
        break;
    case State::Run:
        runAnimation.Update(deltaTime);
        break;
    }
}

void Player::Draw(SpriteRenderer& spriteRenderer) const
{
    // 픽셀아트가 흔들리지 않게 그리는 위치는 정수 픽셀로 맞춘다.
    const float drawX = std::round(feetX - PivotX);
    const float drawY = std::round(feetY - PivotY);

    switch (state)
    {
    case State::Idle:
        spriteRenderer.Draw(idleTexture, drawX, drawY, FrameSize, FrameSize,
                            facingLeft, idleAnimation.GetUvRect());
        break;
    case State::Run:
        spriteRenderer.Draw(runTexture, drawX, drawY, FrameSize, FrameSize,
                            facingLeft, runAnimation.GetUvRect());
        break;
    }
}

void Player::ChangeState(State newState)
{
    if (newState == state)
    {
        return;
    }

    // 새 동작은 첫 프레임부터 보여 준다.
    state = newState;
    switch (state)
    {
    case State::Idle:
        idleAnimation.Reset();
        break;
    case State::Run:
        runAnimation.Reset();
        break;
    }
}
