# 먹 까마귀 만들기 가이드

2026-12-11. 폴더 정리 뒤 경로 기준(`src/Game/Enemies/`, `src/Game/World/`).
바뀌는 줄에는 ★를 붙였다. 순서대로 하고, 단계가 끝날 때마다 체크한다.

## 할 일 체크리스트

- [ ] 1. 부모 `Enemy` 고치기 → 빌드 → 졸개·방패 무사가 전과 같은지 확인
- [ ] 2. 까마귀 그림 불러오기 (`EnemyResources`)
- [ ] 3. `Crow.h` 만들기
- [ ] 4. `Crow.cpp` 만들기 (TODO 맴돌기·① 예고·② 올라가기는 직접 짜기)
- [ ] 5. 맵 글자 `C`, `Game`에서 만들기, 마당에 두 마리 두기
- [ ] 6. 프로젝트 등록 (cpp/h, PNG 4장)
- [ ] 7. 게임에서 확인 (맨 아래 목록)

---

## 0. 큰 그림

까마귀는 졸개와 두 가지가 다르다.

- **중력을 받지 않는다.** 공중에 떠 있다.
- **움직이는 방식이 다르다.** 걷지 않고 날며, 제자리 할퀴기 대신 대각선으로 내리꽂는다.

맞기·표식·흩어지기·그리기는 졸개와 똑같다. 그래서 방패 무사처럼 `Enemy`를 물려받고, "움직임"만 통째로 바꿔 끼울 수 있게 부모를 조금 고친다.

상태는 부모의 `State`를 그대로 쓴다. 까마귀 내리꽂기 시트 4칸이 부모의 공격 그림 규칙(0·1 예고, 2 공격, 3 회복)과 같아서 **그리기 코드는 하나도 안 짜도 된다.**

| 부모 상태 | 까마귀가 하는 일 | 그림 (부모가 알아서 그림) |
|---|---|---|
| `Patrol` | 주인공 머리 옆 위로 날아가 맴돌기 | 날기 4칸 |
| `Windup` | 제자리에서 노려보기 (빨간 깜빡임·원) | 내리꽂기 0·1칸 |
| `Strike` | 주인공 쪽으로 대각선 내리꽂기 | 내리꽂기 2칸 |
| `Recover` | 위로 날아 올라가기 | 내리꽂기 3칸 |

---

## 1. 부모 `Enemy` 고치기

### 1-1. `Update`를 "공통 부분"과 "움직임"으로 나누기

파일: `src/Game/Enemies/Enemy.cpp` (169줄 `Enemy::Update`)

**지금 코드**

```cpp
void Enemy::Update(float deltaTime, float targetX, float targetY)
{
    ApplyGravity(deltaTime);
    ...
    if (state == State::Patrol)
    {
        UpdatePatrol(deltaTime, targetX, targetY);
    }
    else
    {
        UpdateAttack(deltaTime);
    }
    UpdateMarks(deltaTime);
}
```

**문제**

- 까마귀가 `Update`를 통째로 덮어쓰면, `private`에 있는 공통 처리(맞기 `staggerTime`, 표식, 흩어지기)를 못 한다.
- 덮어쓰지 않으면 중력에 떨어지고 땅을 걸어 다닌다.

**고친 코드**: 바뀌는 부분만 가상 함수로 뺀다.

```cpp
void Enemy::Update(float deltaTime, float targetX, float targetY)
{
    // 1. 중력: 공중이면 떨어지고, 땅에 닿으면 멈춘다. (나는 적은 받지 않는다)
    if (UsesGravity())                                    // ★
    {                                                     // ★
        ApplyGravity(deltaTime);
    }                                                     // ★
    ... (죽음·번쩍임·쿨타임·멈칫은 그대로) ...

    stateTime += deltaTime;                               // ★ 모든 상태에서 시간을 센다
    UpdateBehavior(deltaTime, targetX, targetY);          // ★ 움직임은 종류마다 다르다
    UpdateMarks(deltaTime);
}

// ★ 새 함수: 졸개·방패 무사의 움직임 (원래 Update에 있던 if/else를 그대로 옮긴다)
void Enemy::UpdateBehavior(float deltaTime, float targetX, float targetY)
{
    if (state == State::Patrol)
    {
        UpdatePatrol(deltaTime, targetX, targetY);
    }
    else
    {
        UpdateAttack(deltaTime);
    }
}
```

`UpdateAttack`(294줄) 맨 앞의 `stateTime += deltaTime;`(297줄)은 **지운다.** 이제 `Update`에서 세므로, 남겨 두면 두 번 세져서 예고가 절반 시간에 끝난다.

```cpp
void Enemy::UpdateAttack(float deltaTime)
{
    // stateTime += deltaTime;   ★ 지운다 (Update에서 센다)
```

### 1-2. 자식이 쓸 도구를 `protected`에 추가하기

파일: `src/Game/Enemies/Enemy.h` (`protected:` 안, 144줄 `GetOverrideFrame` 아래)

**문제**: 까마귀가 상태를 바꾸고, 공격 상자를 만들고, 날개 그림을 넘기려면 `state`, `stateTime`, `pendingAttackBox`, `walkAnimation`을 만져야 한다. 그런데 모두 `private`이다.

**고친 코드**

```cpp
    // ★ 움직임 바꿔 끼우기 (나는 적 등). 기본 = 순찰·할퀴기
    virtual void UpdateBehavior(float deltaTime, float targetX, float targetY);
    virtual bool UsesGravity() const { return true; }  // ★ 나는 적은 false

    // ★ 자식이 상태를 직접 돌릴 때 쓰는 도구
    void ChangeState(State newState) { state = newState; stateTime = 0.0f; }
    float GetStateTime() const { return stateTime; }
    bool IsAttackReady() const { return attackCooldown <= 0.0f; }
    void StartAttackCooldown() { attackCooldown = stats.attackCooldown; }
    void SetAttackBox(const AttackBox& box) { pendingAttackBox = box; attackBoxPending = true; }
    void AnimateWalk(float deltaTime) { walkAnimation.Update(deltaTime); }  // 걷기(날기) 그림 넘기기
```

> **`virtual`이 왜 필요한가**: `Game`은 적을 `Enemy*` 목록으로 갖고 있다. `virtual`이 없으면 까마귀여도 `Enemy::UpdateBehavior`가 불려서 땅을 걸어 다닌다.

**여기서 빌드**하고, 졸개·방패 무사가 전과 똑같이 움직이는지 먼저 확인한다. 동작은 바뀐 게 없어야 한다.

---

## 2. 그림 불러오기

`src/Game/Enemies/Enemy.h` 31줄 아래:

```cpp
    EnemySprites guardian;  // 방패 무사
    EnemySprites crow;      // ★ 먹 까마귀
```

`src/Game/Enemies/Enemy.cpp` `EnemyResources::Load`, 86줄(`ink_guardian_block`) 아래:

```cpp
        !crow.walk.Load(device, enemyFolder + L"ink_crow_fly.png") ||          // ★ 날기를 걷기 자리에
        !crow.attack.Load(device, enemyFolder + L"ink_crow_dive.png") ||       // ★ 0·1 예고, 2 내리꽂기, 3 올라가기
        !crow.hurt.Load(device, enemyFolder + L"ink_crow_hurt.png") ||         // ★
        !crow.dissolve.Load(device, enemyFolder + L"ink_crow_dissolve.png") || // ★
```

95줄(`guardian.hurtFrames = 4;`) 아래:

```cpp
    crow.facesLeft = true;  // ★ 까마귀 그림도 왼쪽을 본다
    crow.hurtFrames = 4;    // ★
```

---

## 3. `src/Game/Enemies/Crow.h` 새로 만들기

```cpp
#pragma once
#include "Game/Enemies/Enemy.h"

// 먹 까마귀. 주인공 머리 위에 떠 있다가, 노려본 뒤 대각선으로 내리꽂는다.
// - 칼이 닿지 않는 높이에서 맴돈다 → 쿠나이로 맞히거나, 점프해서 벤다.
// - 내리꽂은 뒤 다시 올라가는 동안이 칼로 벨 기회.
// - 중력을 받지 않는다. 쓰러지면 공중에서 먹물로 흩어진다.
class Crow : public Enemy
{
public:
    explicit Crow(const EnemyResources& resources);

protected:
    void UpdateBehavior(float deltaTime, float targetX, float targetY) override;
    bool UsesGravity() const override { return false; }

private:
    void UpdateHover(float deltaTime, float targetX, float targetY);  // Patrol: 머리 위로 가서 맴돌기
    void UpdateDive(float deltaTime, float targetX, float targetY);   // Strike: 내리꽂기

    float bobTime = 0.0f;      // 위아래로 살랑이는 시계
    float diveDirX = 0.0f;     // 내리꽂는 방향 (길이 1)
    float diveDirY = 0.0f;
    bool hitThisDive = false;  // 이번 내리꽂기에 이미 공격 상자를 냈는지 (한 번에 한 번만 맞힌다)
};
```

---

## 4. `src/Game/Enemies/Crow.cpp` 만들기

### 4-1. 수치와 생성자

```cpp
#include "Game/Enemies/Crow.h"
#include <algorithm>
#include <cmath>

namespace
{
    EnemyStats MakeCrowStats()
    {
        EnemyStats stats;
        stats.sizeScale = 1.0f;       // 주인공보다 작다 (크기 규칙: 큰 적은 탱커·호랑이·화공만)
        stats.maxHealth = 15;         // 약하다. 쿠나이 몇 방 또는 칼 몇 번
        stats.bodyHalfWidth = 30.0f;  // 그림 속 몸통 x 58~140
        stats.bodyHeight = 110.0f;    // 그림 속 몸통 y 66~176 (발 기준점 176까지)
        stats.markForward = 0.0f;
        stats.markHeight = 150.0f;    // 머리(약 y 40) 위
        stats.windupTime = 0.45f;     // 노려보기 (예고)
        stats.recoverTime = 0.6f;     // 다시 올라가는 시간 = 칼로 벨 기회
        stats.attackCooldown = 1.2f;
        return stats;
    }

    // 맴돌기 (세계 픽셀. 그림 배율을 곱하지 않는다)
    constexpr float NoticeRange = 450.0f;        // 주인공이 가로로 이 안에 오면 다가온다
    constexpr float HoverHeight = 150.0f;        // 주인공 발보다 이만큼 위 (칼 2타 최고 높이 약 130보다 높게)
    constexpr float HoverSide = 120.0f;          // 바로 위가 아니라 옆에 떠서 대각선으로 내리꽂는다
    constexpr float FlySpeed = 160.0f;
    constexpr float DiveReadyDistance = 30.0f;   // 맴돌 자리에 이만큼 가까우면 예고를 시작한다
    constexpr float BobHeight = 6.0f;            // 위아래 살랑임 크기
    constexpr float BobSpeed = 3.0f;             // 살랑임 빠르기 (라디안/초)
    // 내리꽂기
    constexpr float DiveSpeed = 520.0f;
    constexpr float DiveMaxTime = 0.8f;          // 땅에 안 닿아도 이 시간이 지나면 멈춘다
    constexpr float DiveHitRange = 50.0f;        // 주인공 몸 가운데에 이만큼 가까우면 공격 상자를 낸다
    constexpr float PlayerCenterHeight = 40.0f;  // 주인공 발에서 몸 가운데까지 (조준점)
    // 올라가기
    constexpr float RiseSpeed = 180.0f;
}

Crow::Crow(const EnemyResources& resources)
    : Enemy(resources, resources.crow, MakeCrowStats())
{
}
```

### 4-2. 상태마다 나눠 부르기

```cpp
void Crow::UpdateBehavior(float deltaTime, float targetX, float targetY)
{
    bobTime += deltaTime;
    AnimateWalk(deltaTime);  // 날개는 늘 퍼덕인다

    switch (GetState())
    {
    case State::Patrol:
        UpdateHover(deltaTime, targetX, targetY);
        break;
    case State::Windup:
        // 제자리에서 노려본다. 시간이 차면 그 순간 주인공 쪽으로 방향을 정하고 내리꽂는다.
        // TODO ① (4-4)
        break;
    case State::Strike:
        UpdateDive(deltaTime, targetX, targetY);
        break;
    case State::Recover:
        // 위로 날아 올라간다. 시간이 차면 맴돌기로 돌아가고 쿨타임을 건다.
        // TODO ② (4-6)
        break;
    }
}
```

### 4-3. 맴돌기 `UpdateHover` — 직접 짜기

해야 할 일 순서:

1. 주인공이 가로로 `NoticeRange`보다 멀면 제자리에서 살랑이기만 하고 `return`.
2. **맴돌 자리**를 정한다.
   - x = 주인공 발 x + (까마귀가 주인공 오른쪽에 있으면 `+HoverSide`, 왼쪽이면 `-HoverSide`)
   - y = 주인공 발 y − `HoverHeight` + `std::sin(bobTime * BobSpeed) * BobHeight`
3. 그 자리 쪽으로 `FlySpeed`로 움직인다. 방향 벡터를 길이 1로 만들고 `MoveBy(dirX * FlySpeed * deltaTime, dirY * FlySpeed * deltaTime)`.
   - 남은 거리가 한 걸음보다 짧으면 남은 만큼만 움직인다 (안 그러면 자리 근처에서 덜덜 떤다).
4. 주인공 쪽을 본다: `facingLeft = targetX < feetX;`
5. `IsAttackReady()`이고 맴돌 자리와의 거리가 `DiveReadyDistance` 안이면 `ChangeState(State::Windup);`

> 힌트: 거리는 `std::sqrt(dx * dx + dy * dy)`. 0으로 나누지 않게, 거리가 0.001보다 클 때만 나눈다.

### 4-4. TODO ① 예고 → 내리꽂기 시작

```cpp
        if (GetStateTime() >= stats.windupTime)
        {
            // 지금 주인공 몸 가운데를 겨눈다 (예고가 끝나는 순간의 자리. 그 뒤에 피하면 빗나간다)
            const float dx = targetX - feetX;
            const float dy = (targetY - PlayerCenterHeight) - feetY;
            const float length = std::max(0.001f, std::sqrt(dx * dx + dy * dy));
            diveDirX = dx / length;
            diveDirY = dy / length;
            facingLeft = dx < 0.0f;
            hitThisDive = false;
            ChangeState(State::Strike);
        }
```

### 4-5. 내리꽂기 `UpdateDive`

```cpp
void Crow::UpdateDive(float deltaTime, float targetX, float targetY)
{
    const MoveResult result = MoveBy(diveDirX * DiveSpeed * deltaTime, diveDirY * DiveSpeed * deltaTime);

    // 주인공 몸 가운데에 가까워지면 공격 상자를 한 번 낸다. 맞았는지는 Combat이 본다.
    // (매 프레임 내면 한 번 내리꽂기에 여러 번 맞아 멈칫이 계속 걸린다)
    const float dx = targetX - feetX;
    const float dy = (targetY - PlayerCenterHeight) - (feetY - bodyHeight * 0.5f);
    if (!hitThisDive && std::fabs(dx) < DiveHitRange && std::fabs(dy) < DiveHitRange)
    {
        AttackBox box;
        box.left = feetX - bodyHalfWidth;
        box.right = feetX + bodyHalfWidth;
        box.top = feetY - bodyHeight;
        box.bottom = feetY;
        SetAttackBox(box);
        hitThisDive = true;
    }

    // 땅·벽에 닿았거나 너무 오래 내리꽂았으면 올라가기
    if (result.blockedX || result.blockedY || GetStateTime() >= DiveMaxTime)
    {
        ChangeState(State::Recover);
    }
}
```

> `bodyHeight`·`bodyHalfWidth`는 생성자에서 이미 배율을 곱한 값이다. 다시 `GetScale()`을 곱하지 않는다.

### 4-6. TODO ② 올라가기 — 직접 짜기

- 매 프레임 `MoveBy(0.0f, -RiseSpeed * deltaTime);`
- `GetStateTime() >= stats.recoverTime`이면 `ChangeState(State::Patrol);` 그리고 `StartAttackCooldown();`

---

## 5. 맵에 넣기

`src/Game/World/Level.cpp` 147줄:

```cpp
            if (cell == 'E' || cell == 'G' || cell == 'C')   // ★ C = 까마귀
```

같은 파일 140줄 주석과 `src/Game/World/Level.h` 11줄 글자 설명에 `'C'(까마귀)`를 더한다.

`src/Game/Game.cpp` 10줄 아래에 `#include "Game/Enemies/Crow.h"`를 넣고, 93줄:

```cpp
        if (spawn.kind == 'G')
        {
            enemy = std::make_unique<ShieldGuardian>(enemyResources);
        }
        else if (spawn.kind == 'C')                              // ★
        {                                                        // ★
            enemy = std::make_unique<Crow>(enemyResources);      // ★
        }                                                        // ★
```

**적 자리**: 적은 그 칸의 바닥에 발을 두고 생긴다. 까마귀는 떨어지지 않으므로 **공중 칸에 찍으면 거기 떠 있다.**

`assets/levels/stage1_courtyard.txt` 골짜기 하늘에 두 마리를 넣는다. 파일 첫 5줄은 주석·`background`라서 행 r = r+6번째 줄이다.

- 24번째 줄(행 18) 칸 30
- 22번째 줄(행 16) 칸 40

---

## 6. 프로젝트 등록

Rider에서 `Crow.cpp/.h`를 `src/Game/Enemies`에 추가하면 된다. 직접 고친다면 이렇게 쓴다.

`DirectXPractice.vcxproj`:

```xml
    <ClCompile Include="src\Game\Enemies\Crow.cpp" />
    <ClInclude Include="src\Game\Enemies\Crow.h" />
```

`DirectXPractice.vcxproj.filters`:

```xml
    <ClCompile Include="src\Game\Enemies\Crow.cpp">
      <Filter>src\Game\Enemies</Filter>
    </ClCompile>
    <ClInclude Include="src\Game\Enemies\Crow.h">
      <Filter>src\Game\Enemies</Filter>
    </ClInclude>
```

PNG 4장(`ink_crow_fly/dive/hurt/dissolve.png`)은 방패 무사 그림처럼 둘 다 추가한다.

```xml
    <!-- vcxproj -->
    <CopyFileToFolders Include="assets\sprites\enemies\ink_crow_fly.png">
      <DestinationFolders>$(OutDir)assets\sprites\enemies</DestinationFolders>
    </CopyFileToFolders>
    <!-- filters -->
    <CopyFileToFolders Include="assets\sprites\enemies\ink_crow_fly.png">
      <Filter>assets</Filter>
    </CopyFileToFolders>
```

---

## 7. 게임에서 확인할 것

1. 졸개·방패 무사가 전과 똑같이 움직인다 (1단계 직후)
2. 까마귀가 떨어지지 않고 공중에 떠 있다
3. 가까이 가면 머리 옆 위로 와서 살랑인다
4. 빨갛게 깜빡인 뒤 대각선으로 내리꽂는다. 회피(Shift)로 피하면 완벽 회피가 된다
5. 내리꽂은 뒤 올라가는 동안 칼로 벨 수 있다
6. 맴도는 높이에서는 땅에 서서 벤 칼이 안 닿고, 점프 베기·쿠나이로는 맞는다

## 미리 알아 둘 점

- 내리꽂다 주인공과 몸이 겹치면, 몸 밀어내기(`PushEnemiesOutOfPlayer`) 때문에 까마귀가 옆으로 밀린다. 이상해 보이면 밀리지 않게 하는 방법을 같이 정한다.
- 맞으면 부모의 `Stagger`가 상태를 `Patrol`로 되돌린다. 그래서 내리꽂다 맞으면 그 자리에서 다시 맴돌기 시작한다. 의도한 동작이다.
