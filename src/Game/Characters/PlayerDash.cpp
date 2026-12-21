#include "Game/Characters/Player.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Game/Enemies/Enemy.h"
#include "Game/Kunai/Kunai.h"
#include "Game/World/Level.h"
#include "Game/UI/StaminaBar.h"
#include "Graphics/SpriteRenderer.h"

#include "Game/Characters/PlayerTuning.h"

using namespace PlayerTuning;

bool Player::TryStartDash(const Input& input, Kunai& kunai)
{
    if (input.WasPressed(DashKey) && !kunai.IsChain())
        kunai.RequestDash();
    return kunai.ConsumeDashRequest() && StartDash(kunai);
}

bool Player::StartDash(const Kunai& kunai)
{
    executing = false;
    backTarget = nullptr;
    dashAttackQueued = false;
    // 쿠나이가 박힌 면에 따라 설 자리를 정한다.
    const float normalX = kunai.GetSurfaceNormalX();
    const float normalY = kunai.GetSurfaceNormalY();
    wallSide = -normalX;
    wallJumpQueued = false;
    dashEnemySide = 0.0f;
    if (kunai.IsStuckInEnemy())
    {
        const Enemy& enemy = *kunai.GetStuckEnemy();
        if (!AimDashAtEnemy(enemy))
            return false;
    }
    else if (normalY < 0.0f)
    {
        // 바닥·발판 윗면: 그 위에 선다.
        dashTargetX = kunai.GetSurfaceX();
        dashTargetY = kunai.GetSurfaceY();
    }
    else if (normalY > 0.0f)
    {
        // 천장 아랫면: 머리가 천장에 닿게 매달리듯 도착한다.
        dashTargetX = kunai.GetSurfaceX();
        dashTargetY = kunai.GetSurfaceY() + bodyHeight;
    }
    else if (normalX != 0.0f)
    {
        // 벽면: 몸통이 벽에 붙고, 쿠나이가 몸 가운데 높이에 오게 한다.
        dashTargetX = kunai.GetSurfaceX() + normalX * bodyHalfWidth;
        dashTargetY = kunai.GetSurfaceY() + KunaiToFeetY;
    }
    else
    {
        return false;
    }

    const float toX = dashTargetX - feetX;
    const float toY = dashTargetY - feetY;

    // 목표 쪽으로 돌아선다. 바로 위·아래로 가면 지금 방향 그대로 둔다.
    if (toX < 0.0f)
    {
        facingLeft = true;
    }
    else if (toX > 0.0f)
    {
        facingLeft = false;
    }
    // 적에게 가면 도착해서 적을 보고 있어야 한다. 이미 적 앞에 붙어 있어 거의 안 움직이는 경우도 적 쪽을 본다.
    if (dashEnemySide != 0.0f)
    {
        facingLeft = dashEnemySide > 0.0f;  // 적의 오른쪽에 서면 왼쪽(적)을 본다
    }

    // 그림은 오른쪽을 보는 수평 자세다. 왼쪽이면 좌우를 뒤집어 그리므로
    // 기울기도 뒤집힌 그림 기준으로 구한다. 화면 y가 아래로 커서 +가 시계 방향이다.
    const float angle = facingLeft ? std::atan2(-toY, -toX) : std::atan2(toY, toX);
    dashAngle = (toX == 0.0f && toY == 0.0f) ? 0.0f : Clamp(angle, -MaxDashTilt, MaxDashTilt);

    // 땅에서 출발하면 발밑에 먼지. (속도를 0으로 바꾸기 전에 봐야 정확하다.)
    if (IsOnGround())
    {
        dust.Spawn(feetX, feetY, facingLeft);
    }

    // 돌진하는 동안은 떨어지지 않으므로, 낙하 속도는 버린다.
    velocityY = 0.0f;

    // 거리와 상관없이 같은 시간에 도착한다 (DashMoveTime이 0이면 바로).
    dashStartX = feetX;
    dashStartY = feetY;
    dashDuration = DashMoveTime;

    // dashTime, dashArrived 초기화는 ChangeState가 한다.
    ChangeState(State::Dash);
    dashEffects.OnDashStart(feetX, feetY);
    return true;
}

bool Player::AimDashAtEnemy(const Enemy& enemy)
{
    if (!FindDashLanding(enemy,dashTargetX,dashEnemySide)) return false;
    dashTargetY = enemy.GetFeetY();
    facingLeft = dashEnemySide > 0;
    return true;
}

bool Player::FindDashLanding(const Enemy& enemy,float& landingX,float& landingSide) const
{
    if (enemy.IsDead())
        return false;
    const float rear = enemy.IsFacingLeft() ? 1.0f : -1.0f;
    const float y = enemy.GetFeetY();
    // 지상 적은 절벽이나 함정 위에 나타나지 않는다. 좁은 곳은 간격부터 줄인다.
    for (float side : {rear, -rear})
    {
        for (float gap : {BehindGap, 1.0f})
        {
            const float x = enemy.GetFeetX() + side * (enemy.GetBodyHalfWidth() + bodyHalfWidth + gap);
            if (level && (level->OverlapsSolid(x - bodyHalfWidth, y - bodyHeight, x + bodyHalfWidth, y) ||
                          (enemy.NeedsFooting() && !level->IsSolidAt(x, y + 1)) ||
                          level->FindHazardAt(x, y) || level->HitPendulum(x, y, bodyHalfWidth, bodyHeight)))
                continue;
            landingSide = side;
            landingX = x;
            return true;
        }
    }
    return false;
}

void Player::UpdateDash(float deltaTime, Kunai& kunai)
{
    dashTime += deltaTime;

    if (dashArrived)
    {
        if (!TouchingWall())
        {
            ApplyGravity(deltaTime);
        }
        if (dashTime >= (executing ? .115f : DashArriveTime))
        {
            if (TouchingWall())
            {
                facingLeft = wallSide < 0.0f;
                if (wallJumpQueued)
                {
                    StartWallJump();
                }
                else
                {
                    ChangeState(State::WallCling);
                }
            }
            else
            {
                ChangeState(IsOnGround() ? State::Idle : State::Air);
            }
        }
        return;
    }

    // 출발 위치에서 소멸한 다음 목표 지점으로 이동한다.
    if (dashTime < DashStartTime)
    {
        return;
    }

    // 날아간 시간의 비율 (0 → 1)
    const float moveTime = dashTime - DashStartTime;
    const float progress = dashDuration > 0.0f ? std::min(moveTime / dashDuration, 1.0f) : 1.0f;
    // 처음에 확 튀어 나가고 끝에서만 살짝 느려지게 한다 (ease-out).
    // 1 - (1 - p)^3 은 p=0일 때 기울기가 3이라 출발이 아주 빠르고, p=1에서 기울기가 0이다.
    const float remain = 1.0f - progress;
    const float eased = 1.0f - remain * remain * remain;

    // 적이 걸어 다니므로, 적에게 가는 돌진은 매 프레임 목표를 적의 지금 위치로 다시 잡는다.
    if (dashEnemySide != 0.0f && (!kunai.IsStuckInEnemy() || !AimDashAtEnemy(*kunai.GetStuckEnemy())))
    {
        dashEffects.OnDashArrive(feetX, feetY);
        ChangeState(IsOnGround() ? State::Idle : State::Air);
        return;
    }

    // 이번 프레임에 있어야 할 곳. 출발점과 목표 사이를 비율로 정하므로 목표를 지나칠 수 없다.
    const float wantX = dashStartX + (dashTargetX - dashStartX) * eased;
    const float wantY = dashStartY + (dashTargetY - dashStartY) * eased;

    const float previousX = feetX;
    const float previousY = feetY;
    const bool targetIsFree = level &&
        !level->OverlapsSolid(wantX - bodyHalfWidth, wantY - bodyHeight, wantX + bodyHalfWidth, wantY);
    if (dashDuration <= 0.0f && targetIsFree)
    {
        // 순간이동: 도착 자리가 비어 있으면 사이에 계단·벽이 있어도 바로 거기에 나타난다.
        // (길을 따라 움직이면 첫 벽에 걸려 멈춘다. 쿠나이는 날아서 거기까지 갔으니 가는 게 맞다)
        feetX = wantX;
        feetY = wantY;
    }
    else
    {
        // 날아가는 돌진, 또는 도착 자리가 벽에 걸릴 때: 길을 따라 움직인다.
        // 벽이나 모서리에 걸리면 막힌 축만 멈추고 다른 축으로는 미끄러지듯 계속 간다.
        MoveBy(wantX - feetX, wantY - feetY);
    }

    const int frame = GetDashFrame();
    const bool flying = (frame == 1 || frame == 2);
    const bool trailLeft = dashEnemySide != 0 ? feetX < previousX : facingLeft;
    dashEffects.OnDashMove(previousX, previousY, feetX, feetY, trailLeft,
                           dashAnimation.GetUvRectOf(frame), flying ? dashAngle : 0.0f);

    // 목표에 닿았거나, 시간이 다 됐는데 벽에 걸려 더 못 가면 도착으로 친다.
    const float leftX = dashTargetX - feetX;
    const float leftY = dashTargetY - feetY;
    const bool reached = leftX * leftX + leftY * leftY < 1.0f;
    const float movedX = feetX - previousX;
    const float movedY = feetY - previousY;
    const bool stuck = progress >= 1.0f && movedX * movedX + movedY * movedY < 0.25f;
    const bool timedOut = moveTime >= dashDuration + DashFinishTimeout;
    if (reached || stuck || timedOut)
    {
        Enemy* target = kunai.GetStuckEnemy();
        if (reached && target && target->IsFacingLeft() == (dashEnemySide > 0))
        {
            backTarget = target;
            backTime = BackAttackWindow;
            target->DelayTurn(BackAttackWindow + 0.1f);
        }
        if (reached && target && backTarget == target && target->ExecuteFrom(feetX))
        {
            executing = executionPending = true;
            executionX = target->GetFeetX();
            executionY = target->GetFeetY()-target->GetBodyHeight()*.55f;
            backTarget = nullptr;
            dashAttackQueued = false;
        }
        else if (reached && target && kunai.IsChain())
            dashAttackQueued = true;
        kunai.Recall();  // 도착하면 쿠나이 회수
        quickDrawTime = reached && !executing ? BackAttackWindow : 0.0f;
        airSlashUsed = false;
        dashArrived = true;
        canDoubleJump = true;  // 공중에서 도착해도 2단 점프로 이어 갈 수 있다
        canAirDodge = true;    // 공중 회피도 다시 생긴다
        dashTime = 0.0f;
        impactPending = true;
        dashEffects.OnDashArrive(feetX, feetY, backTarget != nullptr);
    }
}

int Player::GetDashFrame() const
{
    if (dashArrived)
    {
        return 3;  // 4번 칸: 도착
    }
    if (dashTime < DashStartTime)
    {
        return 0;  // 1번 칸: 출발
    }
    // 2번(앞으로 벰)과 3번(뒤로 벰)을 번갈아 보여 준다.
    const int swing = static_cast<int>((dashTime - DashStartTime) / DashSwingTime);
    return 1 + swing % 2;
}
