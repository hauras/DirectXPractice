#pragma once

// 일반 먹물 요괴와 보스가 공유하는 공격 동작. 실제 판정과 연출은 InkEnemy에서 처리한다.
enum class InkMove { Sweep, Throw, Swipe, Charge, Leap, Slam, Paint, Warp, Phase, Ambush, TripleClaw, MoonHunt, Quake, SpikeRain,
                     Scrolls, MirrorSweep, Brand, Flood, CrossCut, Counter };
