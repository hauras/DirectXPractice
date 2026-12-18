#pragma once
#include "Game/Kunai/Kunai.h"
#include "Game/Combat.h"
#include <vector>

// R이 참조하는 중앙 쿠나이는 Game이 보유한다. 여기에는 후속타와 보조탄만 남긴다.
class FoxKunai
{
public:
    void Reset() { shots.clear(); cuts.clear(); chains.clear(); }
    void Retire(std::unique_ptr<Kunai> previous);
    void Spread(const Kunai& main, const KunaiResources& resources);
    void ForgetEnemy(const Enemy* enemy);
    Combat::HitFeedback Update(Kunai& main, float dt, const Level& level, EnemyList& enemies, PlumBurst& burst);
    void Draw(SpriteRenderer& renderer, const Texture& white, const KunaiResources& resources,
              const EnemyList& enemies, const Level& level) const;

private:
    struct Cut { float x, y, endX, endY, time = .6f; };
    struct Chain
    {
        float x, y;
        float time = .18f;
        int hops = 0;
        std::vector<const Enemy*> visited;
        const Enemy* Next(const EnemyList& enemies, const Level& level) const;
    };
    std::vector<std::unique_ptr<Kunai>> shots;
    std::vector<Cut> cuts;
    std::vector<Chain> chains;
};
