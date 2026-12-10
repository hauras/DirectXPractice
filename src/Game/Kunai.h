#pragma once
#include <d3d11.h>
#include "Game/Enemy.h"  // EnemyList
#include "Graphics/Texture.h"

class Level;
class SpriteRenderer;

// 주인공이 던지는 쿠나이. 화면에는 하나만 있다.
// 날아가다가 스테이지의 막힌 칸(벽, 천장, 바닥, 발판)에 닿으면 그 자리에 박힌다.
// 적의 몸에 먼저 닿으면 적에게 박혀서 적을 따라 움직인다.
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

    // 날아가다 먼저 닿은 적에게 박히고, 그 적에게 표식을 하나 쌓으므로 적을 바꿀 수 있게 받는다.
    void Update(float deltaTime, const Level& level, EnemyList& enemies);

    // 적이 사라지기 직전에 부른다. 그 적에게 박혀 있었으면 쿠나이도 없앤다 (사라진 적을 가리키지 않게).
    void ForgetEnemy(const Enemy* enemy);
    void Draw(SpriteRenderer& spriteRenderer) const;

    // 날고 있거나 박혀 있으면 true. 돌진은 이때만 쓸 수 있다.
    bool IsActive() const { return state != State::None; }
    bool IsStuck() const { return state == State::Stuck; }

    // 쿠나이 가운데 위치
    float GetX() const { return x; }
    float GetY() const { return y; }

    // 박힌 면. 벽면에 박혔으면 그 면이 바라보는 쪽(바깥쪽) 방향이다.
    // 바닥 윗면이면 (0, -1), 왼쪽을 보는 벽면이면 (-1, 0). 공중에서 멈췄으면 (0, 0).
    float GetSurfaceNormalX() const { return normalX; }
    float GetSurfaceNormalY() const { return normalY; }
    // 칼끝이 면에 닿은 점 (면 위의 점)
    float GetSurfaceX() const { return surfaceX; }
    float GetSurfaceY() const { return surfaceY; }

    // 적에게 박혀 그 적을 따라 움직이는 중이면 true. 돌진은 그 적 앞으로 간다.
    bool IsStuckInEnemy() const { return state == State::StuckEnemy; }
    // 박힌 적. 적에게 박혀 있지 않으면 nullptr.
    const Enemy* GetStuckEnemy() const { return stuckEnemy; }

private:
    enum class State
    {
        None,    // 화면에 없음 (주머니 안)
        Flying,  // 날아가는 중
        Stuck,   // 벽에 박혀 멈춤
        StuckEnemy // 적에 박힘
    };

    Texture texture;
    Texture trailTexture;
    State state = State::None;

    void UpdateTrailEnd();
    float launchX = 0.0f;
    float launchY = 0.0f;
    float trailEndX = 0.0f;
    float trailEndY = 0.0f;
    float trailLength = 0.0f;
    float trailTimeRemaining = 0.0f;

    float x = 0.0f;
    float y = 0.0f;
    float directionX = 1.0f;  // 길이가 1인 방향 벡터
    float directionY = 0.0f;
    float rotation = 0.0f;    // 그릴 때 돌리는 각도 (라디안)

    float normalX = 0.0f;
    float normalY = 0.0f;
    float surfaceX = 0.0f;
    float surfaceY = 0.0f;

    const Enemy* stuckEnemy = nullptr;  // 박힌 적 (가리키기만 하고 소유하지 않는다)
    float stickOffsetX = 0.0f;  // 박힌 순간 적의 발에서 쿠나이 가운데까지 거리
    float stickOffsetY = 0.0f;
};
