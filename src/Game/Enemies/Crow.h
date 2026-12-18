#pragma once
#include "Game/Enemies/Enemy.h"

// 먹 까마귀. 주인공 머리 위에 떠 있다가, 노려본 뒤 대각선으로 내리꽂는다.
// - 칼이 닿지 않는 높이에서 맴돈다 → 쿠나이로 맞히거나, 점프해서 벤다.
// - 내리꽂은 뒤 다시 올라가는 동안이 칼로 벨 기회.
// - 중력을 받지 않는다. 쓰러지면 공중에서 먹물로 흩어진다.
class Crow : public Enemy                             
{
public:
    void Dismiss() { BeginDissolve(); }
    void Draw(SpriteRenderer& renderer) const override;
    explicit Crow(const EnemyResources& resources);   

protected:
    void UpdateBehavior(float deltaTime, float targetX, float targetY) override;  
    bool UsesGravity() const override { return false; }                         

private:
    float warningX = 0, warningY = 0;
    void UpdateHover(float deltaTime, float targetX, float targetY);  
    void UpdateDive(float deltaTime, float targetX, float targetY);
    void UpdatePatrolFlight(float deltaTime);  // 주인공이 멀 때: 처음 자리 근처를 좌우로 난다

    float bobTime = 0.0f;      
    float diveDirX = 0.0f;    
    float diveDirY = 0.0f;
    bool hitThisDive = false;
    // 순찰 비행의 기준이 되는 처음 자리. 생성자 다음에 위치가 정해져서 첫 갱신 때 잡는다.
    float homeX = 0.0f;
    float homeY = 0.0f;
    bool homeSet = false;
};
