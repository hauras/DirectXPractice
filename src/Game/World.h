#pragma once

// 맵이 생기기 전까지 쓰는 임시 세계 크기. 화면 크기와 같다.
// 왼쪽·오른쪽 끝과 천장은 벽, GroundY는 바닥이다.
namespace World
{
    constexpr float Width = 960.0f;
    constexpr float Height = 540.0f;
    constexpr float GroundY = 400.0f;  // 발바닥이 닿는 y
}
