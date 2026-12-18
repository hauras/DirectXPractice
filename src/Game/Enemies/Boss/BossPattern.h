#pragma once
#include "Game/Enemies/InkMove.h"
#include <cstddef>
#include <initializer_list>
#include <vector>

// 보스 한 개체의 전투 진행 상태. 그래픽이나 월드 없이도 패턴을 테스트할 수 있다.
class BossPattern
{
public:
    static BossPattern Tiger();
    static BossPattern Painter();

    // 공격 준비가 끝나고 다음 예고를 시작할 때만 호출한다.
    bool PhaseDue(float healthRatio) const
    {
        return phase + 1 < phases.size() && healthRatio <= phases[phase + 1].enterAt;
    }
    InkMove Next(float healthRatio, float distance = -1.f);
    int HealthFloor(int maximum) const
    {
        return phase + 1 < phases.size() ? static_cast<int>(maximum * phases[phase+1].enterAt + .5f) : 0;
    }
    std::size_t PhaseNumber() const { return phase + 1; }
    float ShotSpeed() const { return phases[phase].shotSpeed; }

private:
    struct Phase
    {
        float enterAt;
        float shotSpeed;
        std::vector<InkMove> cycle;
    };
    explicit BossPattern(std::initializer_list<Phase> definitions);

    std::vector<Phase> phases;
    std::size_t phase = 0;
    std::size_t cursor = 0;
};
