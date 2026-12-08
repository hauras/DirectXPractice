#pragma once
#include "Graphics/SpriteRenderer.h"

// 가로 한 줄로 붙은 스프라이트 시트의 프레임을 시간에 맞춰 넘긴다.
// 그림은 들고 있지 않고 "지금 몇 번째 프레임인지"만 계산한다.
class SpriteAnimation
{
public:
    SpriteAnimation(int frameCount, float frameDuration, bool loop = true)
        : frameCount(frameCount), frameDuration(frameDuration), loop(loop)
    {
    }

    // 처음 프레임으로 되돌린다. 다른 동작에서 넘어올 때 부른다.
    void Reset()
    {
        frame = 0;
        elapsed = 0.0f;
    }

    void Update(float deltaTime)
    {
        elapsed += deltaTime;
        // 프레임이 느려서 deltaTime이 길면 한 번에 여러 프레임을 넘길 수도 있다.
        while (elapsed >= frameDuration)
        {
            elapsed -= frameDuration;
            if (frame + 1 < frameCount)
            {
                ++frame;
            }
            else if (loop)
            {
                frame = 0;
            }
            else
            {
                elapsed = 0.0f;
                break;
            }
        }
    }

    int GetFrame() const { return frame; }

    // 반복하지 않는 애니메이션이 마지막 프레임까지 갔는지
    bool IsFinished() const { return !loop && frame == frameCount - 1; }

    // 지금 프레임이 시트에서 차지하는 영역
    UvRect GetUvRect() const
    {
        const float frameWidth = 1.0f / static_cast<float>(frameCount);
        return UvRect{static_cast<float>(frame) * frameWidth, 0.0f, frameWidth, 1.0f};
    }

private:
    int frameCount;
    float frameDuration;
    bool loop;

    int frame = 0;
    float elapsed = 0.0f;
};
