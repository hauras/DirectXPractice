// Visual Studio Developer Command Prompt, from the project root:
// cl /EHsc /std:c++14 /Isrc tests\BossPatternTests.cpp src\Game\Enemies\Boss\BossPattern.cpp /Fe:BossPatternTests.exe
#include "Game/Enemies/Boss/BossPattern.h"
#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #condition); return 1; } } while (false)

int main()
{
    auto nearTiger = BossPattern::Tiger();
    CHECK(nearTiger.HealthFloor(750) == 375);
    CHECK(nearTiger.Next(1.f, 70.f) == InkMove::Swipe);
    CHECK(nearTiger.Next(.9f, 240.f) == InkMove::Charge);
    CHECK(nearTiger.Next(.5f, 70.f) == InkMove::Phase);
    CHECK(nearTiger.HealthFloor(750) == 0);
    auto nearPainter = BossPattern::Painter();
    CHECK(nearPainter.HealthFloor(1400) == 840);
    CHECK(nearPainter.Next(1.f, 70.f) == InkMove::Sweep);
    CHECK(nearPainter.Next(.6f) == InkMove::Phase);
    CHECK(nearPainter.HealthFloor(1400) == 350);
    CHECK(nearPainter.Next(.25f) == InkMove::Phase);
    CHECK(nearPainter.HealthFloor(1400) == 0);
    CHECK(nearPainter.Next(.25f, 70.f) == InkMove::Flood);

    auto tiger = BossPattern::Tiger();
    for (float hp : {1.f, .501f})
    {
        for (auto move : {InkMove::Charge, InkMove::Swipe, InkMove::Leap, InkMove::Slam})
            CHECK(tiger.Next(hp) == move);
        CHECK(tiger.ShotSpeed() == 420.f);
    }

    CHECK(tiger.Next(.5f) == InkMove::Phase);
    CHECK(tiger.ShotSpeed() == 610.f);
    for (int n=0; n<2; ++n)
        for (auto m : {InkMove::Ambush, InkMove::TripleClaw, InkMove::MoonHunt,
                       InkMove::Quake, InkMove::SpikeRain})
            CHECK(tiger.Next(.1f) == m);
    auto freshTiger = BossPattern::Tiger();
    CHECK(freshTiger.Next(1.f) == InkMove::Charge);
    CHECK(freshTiger.Next(.25f) == InkMove::Phase);
    CHECK(freshTiger.Next(.25f) == InkMove::Ambush);

    auto painter = BossPattern::Painter();
    for (auto move : {InkMove::Paint, InkMove::Warp, InkMove::Sweep, InkMove::Paint})
        CHECK(painter.Next(.601f) == move);
    CHECK(painter.Next(.60f) == InkMove::Phase);
    CHECK(painter.PhaseNumber() == 2);
    for (auto move : {InkMove::Scrolls, InkMove::MirrorSweep, InkMove::Brand, InkMove::MirrorSweep})
        CHECK(painter.Next(.251f) == move);
    CHECK(painter.Next(.25f) == InkMove::Phase);
    CHECK(painter.PhaseNumber() == 3);
    for (int loop=0; loop<2; ++loop)
        for (auto move : {InkMove::Flood, InkMove::CrossCut, InkMove::Brand, InkMove::CrossCut})
            CHECK(painter.Next(.1f) == move);
    auto fresh = BossPattern::Painter();
    CHECK(fresh.Next(1.f) == InkMove::Paint);
    CHECK(fresh.Next(.1f) == InkMove::Phase);
    CHECK(fresh.Next(.1f) == InkMove::Phase);
    CHECK(fresh.Next(.1f) == InkMove::Flood);
    std::puts("BossPattern tests passed");
}