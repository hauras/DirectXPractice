#pragma once
#include <random>

class Player;
class Level;
class SpriteRenderer;

class Camera2D
{
public:
    void Snap(const Player& player, const Level& level, float screenWidth, float screenHeight);
    void Follow(float deltaTime, const Player& player, const Level& level, float screenWidth, float screenHeight);
    void FollowDash() { dashCamera = true; }
    void Shake(float duration = .12f);
    void SetShakeEnabled(bool enabled) { shakeEnabled = enabled; }
    void UpdateShake(float deltaTime);
    void Apply(SpriteRenderer& renderer) const;
    float ShakeX() const { return shakeEnabled ? shakeX : 0; }
    float ShakeY() const { return shakeEnabled ? shakeY : 0; }
    float X() const { return cameraX; }
    float Y() const { return cameraY; }

private:
    bool shakeEnabled = true;
    float cameraX = 0.0f;  // 화면 왼쪽 위의 세계 좌표
    float cameraY = 0.0f;
    bool dashCamera = false;
    float shakeRemaining = 0.0f;
    float shakeX = 0.0f;  // 이번 프레임의 흔들림 (정수 픽셀)
    float shakeY = 0.0f;
    std::mt19937 shakeRandom{2026};
    std::uniform_real_distribution<float> shakeDirection{-1.0f, 1.0f};
};
