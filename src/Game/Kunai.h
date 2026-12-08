#pragma once
#include <d3d11.h>
#include "Graphics/Texture.h"

class SpriteRenderer;

// 주인공이 던지는 쿠나이. 화면에는 하나만 있다.
// 날아가다가 벽이나 천장, 바닥에 닿으면 그 자리에 박힌다.
class Kunai
{
public:
    Kunai() = default;

    Kunai(const Kunai&) = delete;
    Kunai& operator=(const Kunai&) = delete;

    bool Initialize(ID3D11Device* device);

    // (startX, startY)에서 (directionX, directionY) 방향으로 던진다.
    // 방향은 길이와 상관없이 방향만 쓴다. 이미 있던 쿠나이는 사라지고 새로 던진다.
    void Throw(float startX, float startY, float directionX, float directionY);

    // 쿠나이를 화면에서 없앤다. 돌진으로 회수할 때 쓴다.
    void Remove();

    // 날아가던 쿠나이를 그 자리에 멈춘다. 돌진을 누른 순간 부른다.
    void Stop();

    void Update(float deltaTime);
    void Draw(SpriteRenderer& spriteRenderer) const;

    // 날고 있거나 박혀 있으면 true. 돌진은 이때만 쓸 수 있다.
    bool IsActive() const { return state != State::None; }
    bool IsStuck() const { return state == State::Stuck; }

    // 쿠나이 가운데 위치
    float GetX() const { return x; }
    float GetY() const { return y; }

private:
    enum class State
    {
        None,    // 화면에 없음 (주머니 안)
        Flying,  // 날아가는 중
        Stuck,   // 벽에 박혀 멈춤
    };

    Texture texture;
    State state = State::None;

    float x = 0.0f;
    float y = 0.0f;
    float directionX = 1.0f;  // 길이가 1인 방향 벡터
    float directionY = 0.0f;
    float rotation = 0.0f;    // 그릴 때 돌리는 각도 (라디안)
};
