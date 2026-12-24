#include "Game/Game.h"
#include "Core/Input.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float ChainRange = 480.0f;   // 연쇄로 노릴 수 있는 최대 거리
    constexpr float MarkedBonus = 120.0f;  // 표식이 있는 적은 이만큼 가깝게 친다
    constexpr float LinkTimeout = 0.65f;   // 이 안에 다시 처치해야 연쇄 횟수가 이어진다
    constexpr float FlightVolume = 0.86f;
    constexpr float FlightPitchStep = 0.085f;  // 연쇄가 이어질수록 투척음이 높아진다
    constexpr int MaxPitchSteps = 4;

    constexpr float HintScale = 0.52f;   // "R 연쇄 / 처형" 글자 배율
    constexpr float HintHeight = 54.0f;  // 적 머리 위로 띄우는 거리
    constexpr float HintPadding = 6.0f;
    constexpr int InkDropCount = 18;     // 처형할 때 튀는 먹물 방울 수
}

const Enemy* Game::ChainTarget() const
{
    if (chain.remaining <= 0 || !player.CanChain())
        return nullptr;

    // 직접 던진 쿠나이가 있으면, 다 쓰거나 박힌 적이 죽을 때까지 R은 그 쿠나이가 쓴다.
    if (kunai->IsActive() && !(kunai->IsStuckInEnemy() && kunai->GetStuckEnemy()->IsDead()))
        return nullptr;

    const float x = player.GetFeetX();
    const float y = player.GetCenterY();
    const Enemy* target = nullptr;
    float best = ChainRange + 1.0f;
    for (const auto& enemy : enemies)
    {
        if (enemy->IsDead() || enemy->IsBoss() || enemy->IsDamageLocked())
            continue;

        const float ex = enemy->GetFeetX();
        const float ey = enemy->GetCenterY();
        const float distance = std::hypot(ex - x, ey - y);
        if (distance < 1.0f || distance > ChainRange)
            continue;

        // 화면 밖의 적과 벽 너머의 적은 고르지 않는다.
        const bool onScreen = ex >= camera.X() && ex <= camera.X() + screenWidth &&
                              ey >= camera.Y() && ey <= camera.Y() + screenHeight;
        if (!onScreen || level.IsPathBlocked(x, y, ex, ey))
            continue;

        // 적 앞뒤에 설 자리가 없으면 돌진할 수 없다.
        float landingX = 0.0f;
        float side = 0.0f;
        if (!player.FindDashLanding(*enemy, landingX, side))
            continue;

        // 표식이 있는 적을 먼저 노리도록 거리 점수를 낮춘다.
        const float score = distance - (enemy->GetMarkCount() > 0 ? MarkedBonus : 0.0f);
        if (score < best)
        {
            target = enemy.get();
            best = score;
        }
    }
    return target;
}

void Game::UpdateChain(const Input& input, float dt)
{
    chain.cut = std::max(0.0f, chain.cut - dt);
    chain.linkTimeout = std::max(0.0f, chain.linkTimeout - dt);
    if (chain.linkTimeout <= 0.0f)
        chain.links = 0;
    if (chain.remaining <= 0.0f)
        return;

    // 우클릭을 같이 누르면 R은 새로 던지는 쿠나이의 돌진 예약이다.
    if (input.WasPressed('R') && !input.WasRightClicked())
    {
        if (const Enemy* target = ChainTarget())
        {
            const float x = player.GetFeetX();
            const float y = player.GetCenterY();
            kunai = CreateKunai(KunaiKind::Normal, kunaiResources, player.IsAwakened());
            kunai->ThrowChain(x, y, target->GetFeetX() - x, target->GetCenterY() - y);

            ++chain.links;
            chain.linkTimeout = LinkTimeout;
            chain.remaining = 0.0f;  // 다음 연쇄는 이번 적을 처치해야 다시 열린다
            const int pitchSteps = std::min(MaxPitchSteps, chain.links - 1);
            gameAudio->Play(chainFlight, FlightVolume, 1.0f + FlightPitchStep * pitchSteps, 0);
            return;
        }
    }
    chain.remaining = std::max(0.0f, chain.remaining - dt);
}

void Game::DrawChain(SpriteRenderer& renderer) const
{
    DrawChainHint(renderer);
    DrawExecutionCut(renderer);
}

void Game::DrawChainHint(SpriteRenderer& renderer) const
{
    // 지금 R을 누르면 등 뒤에 도착해 처형할 수 있는 적인지
    const auto canFinish = [this](const Enemy& enemy)
    {
        float x = 0.0f;
        float side = 0.0f;
        return enemy.CanExecute() && player.FindDashLanding(enemy, x, side) &&
               enemy.IsFacingLeft() == (side > 0.0f) && !enemy.BlocksAttackFrom(x);
    };

    // 이미 박아 둔 쿠나이로 처형할 수 있으면 그 적이 먼저다.
    const Enemy* stuck = kunai->GetStuckEnemy();
    const bool finishStuck = stuck && !kunai->IsChain() && !player.IsDashing() && canFinish(*stuck);
    const Enemy* target = finishStuck ? stuck : ChainTarget();
    if (!target)
        return;

    const bool lethal = canFinish(*target);
    const TextRenderer& label = lethal ? executeHint : chainHint;
    const float width = label.Width() * HintScale;
    const float left = target->GetFeetX() - width * 0.5f;
    const float top = target->GetFeetY() - target->GetBodyHeight() - HintHeight;
    const float boxWidth = width + HintPadding * 2.0f;
    const SpriteTint background{0.07f, 0.03f, 0.12f, 1.0f, 0.9f};
    const SpriteTint color = lethal ? SpriteTint{1.0f, 0.31f, 0.51f, 1.0f, 1.0f}
                                    : SpriteTint{0.62f, 0.81f, 1.0f, 1.0f, 1.0f};
    renderer.Draw(fadeTexture, left - HintPadding, top, boxWidth, 24.0f, false, {}, 0.0f, background);
    // 밑줄은 연쇄할 수 있는 남은 시간(1초)만큼 줄어든다. 박아 둔 쿠나이는 시간 제한이 없다.
    renderer.Draw(fadeTexture, left - HintPadding, top + 23.0f,
                  boxWidth * (finishStuck ? 1.0f : chain.remaining), 2.0f, false, {}, 0.0f, color);
    label.Draw(renderer, left, top, HintScale, 64, 1.0f);
}

void Game::DrawExecutionCut(SpriteRenderer& renderer) const
{
    if (chain.cut <= 0.0f)
        return;
    const float t = 1.0f - chain.cut / ChainState::CutTime;  // 0 → 1

    // 먹물 방울: 사방으로 튀어 나가다가 아래로 떨어진다.
    const float reach = t * (2.0f - t);
    for (int i = 0; i < InkDropCount; ++i)
    {
        const float angle = i * 2.4f;
        const float distance = (30 + (i * 37) % 68) * reach;
        const float x = chain.x + std::cos(angle) * distance;
        const float y = chain.y - std::abs(std::sin(angle)) * distance * 0.86f + 27.0f * t * t;
        const float size = (3 + i % 5) * (1.0f - 0.62f * t);
        renderer.Draw(fadeTexture, x, y, size * 1.55f, size, false, {}, angle,
                      {0.115f, 0.055f, 0.18f, 1.0f, 1.0f - t * t});
        renderer.Draw(fadeTexture, x, y, size * 0.76f, 1.0f, false, {}, angle,
                      {0.69f, 0.51f, 0.91f, 1.0f, 1.0f - t});
    }

    // 엇갈린 두 줄의 칼빛: 분홍 번짐 위에 얇은 흰 선을 겹친다.
    const float span = 110.0f + 95.0f * t;
    renderer.SetAdditive(true);
    for (float angle : {-0.48f, 0.75f})
    {
        renderer.Draw(enemyResources.aimLine, chain.x - span * 0.5f, chain.y - 2.0f, span, 4.0f, false, {}, angle,
                      {1.0f, 0.12f, 0.38f, 1.0f, 1.0f - t});
        renderer.Draw(fadeTexture, chain.x - span * 0.45f, chain.y - 0.6f, span * 0.9f, 1.2f, false, {}, angle,
                      {1.0f, 0.88f, 0.96f, 1.0f, 1.0f - t});
    }
    renderer.SetAdditive(false);
}
