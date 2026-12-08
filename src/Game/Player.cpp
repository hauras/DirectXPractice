#include "Game/Player.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Game/Kunai.h"
#include "Game/World.h"
#include "Graphics/SpriteRenderer.h"

namespace
{
    constexpr float MoveSpeed = 240.0f;  // 초당 이동 픽셀

    // 쿠나이가 나오는 손 위치 (발 기준). 던지기 그림이 오면 그림의 손 위치로 바꾼다.
    constexpr float HandOffsetX = 24.0f;  // 바라보는 쪽으로
    constexpr float HandOffsetY = -72.0f; // 위로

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

void Player::Update(const Input& input, float deltaTime, Kunai& kunai)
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
    feetX = std::max(0.0f, std::min(feetX, World::Width));

    // 방향을 바꾼 다음에 던져야, 같은 프레임에 돌아서며 던질 때 새 방향으로 날아간다.
    if (input.WasLeftClicked())
    {
        ThrowKunai(input, kunai);
    }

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

void Player::ThrowKunai(const Input& input, Kunai& kunai)
{
    if (input.GetMouseX() < feetX)
    {
        facingLeft = true;
    }
    else
    {
        facingLeft = false;
    }
    // 바라보는 쪽: 오른쪽이면 +1, 왼쪽이면 -1
    const float facing = facingLeft ? -1.0f : 1.0f;

    const float handX = feetX + HandOffsetX * facing;
    const float handY = feetY + HandOffsetY;
    float aimX = input.GetMouseX() - handX;
    float aimY = input.GetMouseY() - handY;
    
    kunai.Throw(handX, handY, aimX, aimY);
}
