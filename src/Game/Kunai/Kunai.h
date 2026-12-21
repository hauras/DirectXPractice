#pragma once
#include <d3d11.h>
#include <memory>
#include "Game/Enemies/Enemy.h"  // EnemyList
#include "Graphics/SpriteRenderer.h"  // SpriteTint (궤적 모양에 쓴다)
#include "Graphics/Texture.h"

class Level;
class SpriteRenderer;

// 숫자키로 고르는 쿠나이 종류. 새 종류가 생기면 여기와 CreateKunai에 하나씩 추가한다.
enum class KunaiKind
{
    Normal,    // 기본: 스태미나 안 씀
    Explosive, // 폭화: 맞으면 피해·표식 2개, 박히고 잠깐 뒤 터짐
    Piercing,  // 관통: 적을 뚫고 지나가며 모두에게 피해·표식, 벽에 박힘
};
constexpr int KunaiKindCount = 3;  // 종류 수 (KunaiSelector 칸 수)

// 종류마다 다른 정보 (GetKunaiInfo 표)
struct KunaiInfo
{
    float Cost(bool awakened) const { return awakened ? cost * .5f : cost; }
    float cost;  // 던질 때 쓰는 스태미나 (기본은 0)
};
const KunaiInfo& GetKunaiInfo(KunaiKind kind);

// 쿠나이 그림. 쿠나이는 던질 때마다 새로 만들므로 그림은 한 번만 불러 두고 가리킨다.
struct KunaiResources
{
    Texture fox[KunaiKindCount];
    const Texture& Sprite(KunaiKind kind, bool awakened) const
    {
        if (awakened) return fox[static_cast<int>(kind)];
        return kind == KunaiKind::Explosive ? explosive : kind == KunaiKind::Piercing ? piercing : normal;
    }
    Texture normal;
    Texture explosive;
    Texture piercing;
    Texture trail;
    Texture pierceTrail;   // 관통 궤적 (256×16, 흰 심지 + 연보라)
    Texture pierceImpact;  // 관통 섬광 (64×64 칸 4개)
    bool Load(ID3D11Device* device);
};

// 날아가다 벽·바닥에 닿으면 박히고, 적에 닿으면 적에게 박혀 따라 움직인다.
// 종류마다 다른 순간(적에 박힐 때, 박혀 있는 동안, 그림)만 자식이 덮어쓴다.
class Kunai
{
public:
    explicit Kunai(const KunaiResources& resources, bool empowered = false) : resources(resources), awakened(empowered) {}
    bool IsAwakened() const { return awakened; }
    virtual KunaiKind Kind() const { return KunaiKind::Normal; }
    float Angle() const { return rotation; }
    float StartX() const { return launchX; }
    float StartY() const { return launchY; }
    virtual ~Kunai() = default;

    Kunai(const Kunai&) = delete;
    Kunai& operator=(const Kunai&) = delete;

    // (startX, startY)에서 (directionX, directionY) 쪽으로 던진다. 방향 길이는 상관없다.
    void Throw(float startX, float startY, float directionX, float directionY);
    void ThrowAt(float x, float y, float aimX, float aimY, const Level& level, const EnemyList& enemies);

    // 돌진으로 회수할 때, 폭화가 터질 때
    void Remove();
    virtual void Recall() { Remove(); }

    // 비행 중 입력은 이번 투척에만 예약하고, 박힌 뒤 한 번 소비한다.
    void RequestDash() { dashRequested = IsActive(); }
    void ThrowChain(float x, float y, float dx, float dy)
    {
        Throw(x,y,dx,dy);
        chain = IsFlying();
    }
    bool IsChain() const { return chain; }
    bool ConsumeDashRequest();

    void Update(float deltaTime, const Level& level, EnemyList& enemies);

    // 적이 사라지기 직전에 부른다. 그 적에게 박혀 있었으면 쿠나이도 없앤다.
    virtual void ForgetEnemy(const Enemy* enemy);
    void Draw(SpriteRenderer& spriteRenderer) const;

    // 방금 터졌으면 터진 자리를 담고 한 번만 true (Combat이 주변 적에게 피해를 준다)
    virtual const Enemy* ExplosionSource() const { return nullptr; }
    virtual bool ConsumeExplosion(float& /*outX*/, float& /*outY*/) { return false; }

    // 날고 있거나 박혀 있으면 true.
    bool HitStone() const { return stoneHit; }
    bool IsActive() const { return state != State::None; }
    bool IsFlying() const { return state == State::Flying; }
    bool IsStuck() const { return state == State::Stuck; }

    // 쿠나이 가운데 위치
    float GetX() const { return x; }
    float GetY() const { return y; }

    // 박힌 면의 바깥 방향. 바닥 윗면 (0, -1), 왼쪽을 보는 벽 (-1, 0), 공중 (0, 0)
    float GetSurfaceNormalX() const { return normalX; }
    float GetSurfaceNormalY() const { return normalY; }
    // 칼끝이 면에 닿은 점 (면 위의 점)
    float GetSurfaceX() const { return surfaceX; }
    float GetSurfaceY() const { return surfaceY; }

    // 적에게 박혀 그 적을 따라 움직이는 중이면 true. 돌진은 그 적 앞으로 간다.
    bool IsStuckInEnemy() const { return state == State::StuckEnemy; }
    Enemy* GetStuckEnemy() { return stuckEnemy; }
    const Enemy* GetStuckEnemy() const { return stuckEnemy; }

protected:
    // 적 몸에 닿는 순간. true면 박히고, false면 박히지 않고 계속 날아간다 (관통).
    // (hitX, hitY) = 칼끝이 닿은 점. 기본은 표식 1개를 쌓고 박힌다.
    virtual bool OnHitEnemy(Enemy& enemy, float /*hitX*/, float /*hitY*/)
    {
        enemy.AddMark();
        if (chain) enemy.AddMark();
        return true;
    }
      // 보통 쿠나이는 방패 정면에 박히지만 표식은 남기지 않는다.
    virtual bool PassesShield() const { return false; }
    virtual void UpdateStuck(float /*deltaTime*/) {}            // 벽이나 적에 박혀 있는 동안 매 프레임
    const Texture& GetSprite() const { return resources.Sprite(Kind(), awakened); }

    // 날아갈 때 뒤에 늘어나는 궤적의 모양. 관통은 더 길고 하얗다.
    struct TrailStyle
    {
        const Texture* texture;
        SpriteTint tint;  // tint.opacity = 가장 진할 때의 투명도
        float maxLength;
        float height;
    };
    virtual TrailStyle GetTrailStyle() const;

    // 쿠나이와 함께 갱신·그리는 자식만의 이펙트 (관통 섬광). 쿠나이가 사라진 뒤(None)에도 불린다.
    virtual void UpdateEffects(float /*deltaTime*/) {}
    virtual void DrawEffects(SpriteRenderer& /*spriteRenderer*/) const {}

    float GetRotation() const { return rotation; }

    const KunaiResources& resources;
    const bool awakened;
    float launchX = 0.0f;  // 던진 자리. 폭화가 적을 밀어낼 방향에 쓴다
    float launchY = 0.0f;

private:
    enum class State
    {
        None,      // 화면에 없음 (주머니 안)
        Flying,    // 날아가는 중
        Stuck,     // 벽에 박혀 멈춤
        StuckEnemy // 적에 박힘
    };

    State state = State::None;
    bool chain = false;
    bool dashRequested = false;
    bool terrainAim = false;
    bool stoneHit = false, onSeal = false, aimedSeal = false;
    float sealX = 0, sealY = 0;

    void UpdateTrailEnd();
    float trailEndX = 0.0f;
    float trailEndY = 0.0f;
    float trailLength = 0.0f;
    float trailTimeRemaining = 0.0f;

    float x = 0.0f;
    float y = 0.0f;
    float directionX = 1.0f;  // 길이가 1인 방향 벡터
    float directionY = 0.0f;
    float rotation = 0.0f;    // 그릴 때 돌리는 각도 (라디안)

    float normalX = 0.0f;
    float normalY = 0.0f;
    float surfaceX = 0.0f;
    float surfaceY = 0.0f;

    Enemy* stuckEnemy = nullptr;  // 박힌 적 (가리키기만 하고 소유하지 않는다)
    float stickOffsetX = 0.0f;  // 박힌 순간 적의 발에서 쿠나이 가운데까지 거리
    float stickOffsetY = 0.0f;
};

// 종류에 맞는 쿠나이를 만든다
std::unique_ptr<Kunai> CreateKunai(KunaiKind kind, const KunaiResources& resources, bool awakened = false);
