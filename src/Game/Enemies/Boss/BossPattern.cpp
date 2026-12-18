#include "Game/Enemies/Boss/BossPattern.h"
#include <cassert>

BossPattern::BossPattern(std::initializer_list<Phase> definitions) : phases(definitions)
{
    assert(!phases.empty() && phases.front().enterAt == 1.f);
    for (std::size_t i = 0; i < phases.size(); ++i)
    {
        assert(!phases[i].cycle.empty());
        assert(i == 0 || phases[i].enterAt < phases[i-1].enterAt);
    }
}

BossPattern BossPattern::Tiger()
{
    return BossPattern{
        {1.f, 420.f, {InkMove::Charge, InkMove::Swipe, InkMove::Leap, InkMove::Slam}},
        {.5f, 610.f, {InkMove::Ambush, InkMove::TripleClaw, InkMove::MoonHunt,
                      InkMove::Quake, InkMove::SpikeRain}}
    };
}

BossPattern BossPattern::Painter()
{
    const std::vector<InkMove> cycle{InkMove::Paint, InkMove::Warp, InkMove::Sweep, InkMove::Paint};
    return BossPattern{
        {1.f, 345.f, cycle},
        {.60f, 545.f, {InkMove::Scrolls, InkMove::MirrorSweep, InkMove::Brand, InkMove::MirrorSweep}},
        {.25f, 620.f, {InkMove::Flood, InkMove::CrossCut, InkMove::Brand, InkMove::CrossCut}}
    };
}

InkMove BossPattern::Next(float healthRatio, float distance)
{
    if (PhaseDue(healthRatio))
    {
        // 같은 공격 순서는 중단한 위치에서 이어 간다. 새 순서라면 첫 동작부터 시작한다.
        if (phases[phase].cycle != phases[phase + 1].cycle)
            cursor = 0;
        ++phase;
        return InkMove::Phase;
    }

    const auto& cycle = phases[phase].cycle;
    const InkMove move = cycle[cursor];
    cursor = (cursor + 1) % cycle.size();
    if (distance >= 0.f)
    {
        if (distance > 135.f && move == InkMove::Swipe) return InkMove::Charge;
        if (distance > 135.f && move == InkMove::Sweep) return InkMove::Paint;
        if (distance < 100.f && move == InkMove::Charge) return InkMove::Swipe;
        if (distance < 100.f && move == InkMove::Paint) return InkMove::Sweep;
    }
    return move;
}
