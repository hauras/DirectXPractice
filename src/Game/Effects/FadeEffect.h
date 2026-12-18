#pragma once
#include <algorithm>

class FadeEffect
{
public:
    void BeginIn(float seconds) { darkness = 1; elapsed = 0; duration = seconds; phase = Phase::In; }
    void BeginOut(float seconds) { darkness = 0; elapsed = 0; duration = seconds; phase = Phase::Out; }
    bool Active() const { return phase != Phase::Idle; }
    bool FadingOut() const { return phase == Phase::Out; }
    float Darkness() const { return darkness; }

    // 완료되는 프레임에만 true. 검게 덮인 경우 다음 장면의 페이드 인까지 유지한다.
    bool Update(float dt)
    {
        if (!Active())
            return false;
        elapsed += dt;
        const float progress = duration > 0 ? std::min(1.f, elapsed / duration) : 1.f;
        darkness = FadingOut() ? progress : 1.f - progress;
        if (progress < 1.f)
            return false;
        phase = Phase::Idle;
        return true;
    }

private:
    enum class Phase { Idle, In, Out };
    Phase phase = Phase::Idle;
    float elapsed = 0;
    float duration = 0;
    float darkness = 0;
};
