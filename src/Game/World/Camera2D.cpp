#include "Game/World/Camera2D.h"
#include "Game/World/Level.h"
#include "Game/Characters/Player.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float ShakeTime = 0.12f;
    constexpr float ShakeStrength = 4.0f;  // 처음 흔들림 크기 (픽셀). 시간이 지나며 0으로 줄어든다

    // 카메라: 캐릭터를 부드럽게 따라간다. 값이 클수록 빨리 따라붙는다.
    constexpr float CameraFollow = 10.0f;
    constexpr float CameraFeetRatio = 0.65f;  // 발이 화면 위에서부터 이 비율 높이에 오게 한다

    float ClampCamera(float value, float levelSize, float screenSize)
    {
        // 스테이지 밖이 보이지 않게 자른다. 스테이지가 화면보다 작으면 0에 둔다.
        return std::max(0.0f, std::min(value, levelSize - screenSize));
    }
}

void Camera2D::Snap(const Player& player, const Level& level, float screenWidth, float screenHeight)
{
    dashCamera = false;
    shakeX = shakeY = shakeRemaining = 0.f;
    cameraX = ClampCamera(player.GetFeetX() - screenWidth * 0.5f, level.GetWidth(), screenWidth);
    cameraY = ClampCamera(player.GetFeetY() - screenHeight * CameraFeetRatio, level.GetHeight(), screenHeight);
}

void Camera2D::Shake(float duration)
{
    shakeRemaining = std::max(shakeRemaining, duration);
}

void Camera2D::Apply(SpriteRenderer& renderer) const
{
    renderer.SetCameraOffset(std::round(-cameraX) + (shakeEnabled ? shakeX : 0),
                             std::round(-cameraY) + (shakeEnabled ? shakeY : 0));
}

void Camera2D::UpdateShake(float deltaTime)
{
    // 흔들림은 남은 시간에 비례해 점점 약해진다. 픽셀아트라 정수 픽셀로만 흔든다.
    shakeX = 0.0f;
    shakeY = 0.0f;
    if (shakeRemaining > 0.0f)
    {
        const float strength = ShakeStrength * (shakeRemaining / ShakeTime);
        shakeX = std::round(shakeDirection(shakeRandom) * strength);
        shakeY = std::round(shakeDirection(shakeRandom) * strength);
        shakeRemaining -= deltaTime;
    }
}

void Camera2D::Follow(float deltaTime, const Player& player, const Level& level, float screenWidth, float screenHeight)
{
    // 카메라는 캐릭터 쪽으로 남은 거리의 일정 비율씩 다가간다. 빠른 돌진 뒤에도 부드럽게 따라붙는다.
    const float targetX = ClampCamera(player.GetFeetX() - screenWidth * 0.5f, level.GetWidth(), screenWidth);
    const float targetY = ClampCamera(player.GetFeetY() - screenHeight * CameraFeetRatio,
                                      level.GetHeight(), screenHeight);
    const float follow = dashCamera ? 0.80f : std::min(1.0f, CameraFollow * deltaTime);
    cameraX += (targetX - cameraX) * follow;
    cameraY += (targetY - cameraY) * follow;
    if (dashCamera)
    {
        // 화면 폭보다 긴 이동에서도 도착 지점과 주변 지형을 즉시 보여 준다.
        cameraX = std::max(targetX - 0.14f * screenWidth, std::min(cameraX, targetX + 0.14f * screenWidth));
        cameraY = std::max(targetY - 0.12f * screenHeight, std::min(cameraY, targetY + 0.12f * screenHeight));
        dashCamera = false;
    }
}
