#pragma once
#include "Game/Characters/CharacterBase.h"
#include <algorithm>

namespace PlayerTuning
{
    constexpr float MoveSpeed = 400.0f;  // 픽셀/초
    constexpr float WallClimbSpeed = 180.0f;
    constexpr float WallJumpTime = 0.18f;
    constexpr float HurtDuration = 0.16f;
    constexpr float HurtGroundDistance = 35.0f;
    constexpr float HurtAirDistance = 55.0f;
    constexpr float HurtFlashTime = 0.05f;
    constexpr float DeathDuration = 1.0f;
    constexpr float DeathFallLimit = 1.2f;

    inline int MotionFrame(float time, float duration)
    {
        return std::min(3, static_cast<int>(4.0f * time / duration));
    }
    constexpr int DashKey = 'R';
    constexpr float BackAttackWindow = 0.30f;
    constexpr float BehindGap = 14.0f;
    constexpr int JumpKey = VK_SPACE;

    // 점프
    constexpr float JumpSpeed = 800.0f;       // 높이 = 속도² / (2 × 중력) ≈ 160px
    constexpr float JumpSquatTime = 0.05f;    // 1번 칸(웅크림)이 지나야 뛰어오른다
    constexpr float TakeoffShowTime = 0.08f;  // 2번 칸(박차고 오름)
    constexpr float PeakSpeedBand = 180.0f;   // 위아래 속도가 이보다 작으면 꼭대기(4번 칸)
    constexpr float LandTime = 0.08f;         // 6번 칸(착지)
    constexpr float DoubleJumpSpeed = 670.0f; // 높이 약 112px (첫 점프의 70%)
    constexpr float DoubleJumpTime = 0.3f;    // 6칸 × 0.05초

    constexpr float S = CharacterBase::Scale;  // 그림 기준 거리에 곱하는 배율
    // 쿠나이가 나오는 손 위치 (발 기준, 던지기 4번 칸)
    constexpr float HandOffsetX = 60.0f * S;
    constexpr float HandOffsetY = -66.0f * S;
    constexpr int ThrowReleaseFrame = 2;  // 50ms 뒤 손을 편다.

    // 돌진: 잠깐 웅크렸다가 목표에 나타난다. 빈 길은 잔상·빛줄기가 채운다.
    constexpr float DashMoveTime = 0.0f;       // 0 = 순간이동. 0.08쯤이면 날아가 보인다
    constexpr float DashStartTime = 1.0f / 60.0f;
    constexpr float DashSwingTime = 0.05f;     // 2·3번 칸을 번갈아 보여 주는 간격
    constexpr float DashArriveTime = 0.05f;
    constexpr float KunaiToFeetY = 56.0f * S;  // 쿠나이 위치에 몸 가운데가 오게 발을 내리는 거리
    constexpr float MaxDashTilt = 1.05f;       // 날아가는 칸 최대 기울기 (라디안, 약 60도)
    constexpr float DashFinishTimeout = 0.15f; // 벽에 걸려도 이 시간이 지나면 도착으로 친다

    // 회피: 방향키 쪽으로(안 누르면 뒤로) 미끄러진다. 하는 동안 무적
    constexpr int DodgeKey = VK_SHIFT;
    constexpr float DodgeTime = 0.25f;
    constexpr float DodgeDistance = 180.0f;     // 처음 빠르고 끝에서 느려진다
    constexpr float DodgeCooldownTime = 0.4f;
    constexpr float PerfectDodgeWindow = 0.12f; // 시작 후 이 안에 공격이 닿으면 완벽 회피
    constexpr float DodgeGhostInterval = 0.04f; // 흰 잔상 간격
    constexpr int DodgeFrame = 0;               // 돌진 시트 1번 칸(웅크림)을 쓴다

    // 칼 베기 3연타: 시트 11칸을 세 타가 나눠 쓴다
    constexpr float AttackFrameTimes[11] = {
        0.04f, 0.06f, 0.06f, 0.08f,  // 1타 찌르기: 0~3
        0.05f, 0.06f, 0.08f,         // 2타 올려 베기: 4~6
        0.08f, 0.07f, 0.10f, 0.10f,  // 3타 내려 베기: 7~10 (10은 칼 넣기)
    };
    constexpr int AttackFirstFrame[3] = {0, 4, 7};
    constexpr int AttackActiveFrame[3] = {1, 5, 8};  // 이 칸이 되는 순간 칼 상자를 만든다
    constexpr int AttackLastFrame[3] = {3, 6, 10};
    constexpr int AttackHitCount = 3;
    // 칼 상자 (발 기준, 오른쪽을 볼 때). 베기 궤적 그림과 맞췄다. 3타는 몸을 감아 앞뒤를 다 벤다
    constexpr float AttackBoxFront[3] = {130.0f * S, 120.0f * S, 130.0f * S};
    constexpr float AttackBoxBack[3] = {10.0f * S, 20.0f * S, 130.0f * S};
    constexpr float AttackBoxHeight[3] = {120.0f * S, 200.0f * S, 110.0f * S};
    constexpr float AttackBoxBelow = 4.0f;  // 땅에 선 적의 발에 닿게 발보다 조금 아래까지
    constexpr float AttackStepSpeed = 300.0f;  // 베는 칸까지 앞으로 미끄러지는 속도
    // 방패에 막혔을 때 튕기는 속도·마찰. 밀리는 거리 ≈ 속도² / (2 × 마찰) ≈ 20px
    constexpr float BlockRecoilSpeed = 280.0f;
    constexpr float BlockRecoilFriction = 2000.0f;

    // 베기 궤적 (slash_vfx.png): 384칸 가로 4 × 세로 3. 줄 = 타, 칸 = 굵음 → 얇아짐 → 조각 → 꽃잎
    // 그림은 칸의 (192, 330)에 발이 있는 캐릭터 기준이다.
    constexpr float SlashCellSize = 384.0f;
    constexpr int SlashColumns = 4;
    constexpr int SlashRows = 3;
    constexpr float SlashFrameTimes[SlashColumns] = {0.03f, 0.05f, 0.05f, 0.06f};
    // 오른쪽을 볼 때 칸 왼쪽 위가 발에서 떨어진 거리
    constexpr float SlashOffsetX[SlashRows] = {-112.0f, -142.0f, -192.0f};
    constexpr float SlashOffsetY[SlashRows] = {-350.0f, -330.0f, -330.0f};
    // 칸에서 이 높이보다 위는 캐릭터 뒤, 아래는 앞에 그린다 (3타 링이 몸을 감아 보이게)
    constexpr float SlashSplitY[SlashRows] = {0.0f, 384.0f, 260.0f};
    constexpr float SlashScale[SlashRows] = {0.75f * S, 0.75f * S, 0.75f * S};

    // 발밑 먼지: 달리기 시트에서 발이 땅을 딛는 칸
    constexpr int RunStepFrameA = 0;
    constexpr int RunStepFrameB = 4;
    constexpr float RunDustBehind = 20.0f * S;  // 발보다 이만큼 뒤에서 피어난다
    constexpr float LandDustSpread = 12.0f * S; // 착지 먼지 두 개의 좌우 간격

    inline float Clamp(float value, float low, float high)
    {
        return std::max(low, std::min(value, high));
    }
}
