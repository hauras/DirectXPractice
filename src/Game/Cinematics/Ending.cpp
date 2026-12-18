#include "Game/Cinematics/Ending.h"
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <cmath>
#include <cwchar>

namespace
{
    // 0~1로 자른다. 나타나기·사라지기 비율에 쓴다.
    float Unit(float t) { return std::max(0.0f, std::min(1.0f, t)); }

    // 기준 화면 1280×720. 다른 크기에서는 이 비율로 키우거나 줄인다.
    constexpr float BaseWidth = 1280.0f;
    constexpr float BaseHeight = 720.0f;
    constexpr std::size_t ShowAll = 512;  // TextRenderer::Draw에 넘기는 "글자 전부 보이기"

    // 단계별 시간 (초)
    constexpr float LastHitTime = 1.5f;      // 화공이 흩어지는 마지막 일격
    constexpr float LastHitFlash = 0.2f;     // 그중 처음 하얗게 번쩍이는 시간
    constexpr float LastHitDarken = 0.85f;   // 이때부터 화면이 어두워진다
    constexpr float SceneTime = 6.5f;        // 봉인·아침 장면 하나가 자동으로 넘어가는 시간
    constexpr float SceneTextDelay = 0.55f;  // 장면이 밝아진 뒤 글자가 나오기 시작하는 시간
    constexpr float SceneFade = 0.5f;        // 장면 앞뒤 페이드
    constexpr float ResultsTime = 12.0f;     // 결과 화면이 자동으로 넘어가는 시간
    constexpr float ResultsSkipAfter = 0.8f; // Space를 받기 시작하는 시간 (실수로 넘기지 않게)
    constexpr float CreditTime = 9.0f;
    constexpr float CreditSkipAfter = 0.6f;

    // 색 (r, g, b, fill, opacity)
    constexpr SpriteTint Night{0.025f, 0.012f, 0.06f, 1.0f, 1.0f};   // 화면을 덮는 밤색
    constexpr SpriteTint Flash{1.0f, 0.84f, 1.0f, 1.0f, 0.8f};       // 마지막 일격 번쩍임
    constexpr SpriteTint Panel{0.065f, 0.028f, 0.125f, 1.0f, 0.91f}; // 결과 상자 바탕
    constexpr SpriteTint Edge{0.98f, 0.64f, 0.8f, 1.0f, 0.85f};      // 결과 상자 테두리·구분선
    constexpr SpriteTint Foxfire{1.0f, 0.5f, 1.0f, 1.0f, 1.0f};      // 봉인 장면의 여우불 고리

    // 결과 상자 (기준 화면 픽셀, 상자 가운데 기준)
    constexpr float ResultsCenterX = 0.73f;  // 화면 폭 비율
    constexpr float ResultsCenterY = 0.49f;  // 화면 높이 비율
    constexpr float PanelTop = -246.0f;
    constexpr float PanelWidth = 526.0f;
    constexpr float PanelHeight = 500.0f;
    constexpr float PanelBottomLine = 251.0f;
    constexpr float DividerWidth = 410.0f;
    constexpr float TopDivider = -116.0f;
    constexpr float BottomDivider = 161.0f;
    constexpr float RowFirst = -88.0f;    // 첫 줄 위치
    constexpr float RowGap = 62.0f;       // 줄 간격
    constexpr float RowHalfWidth = 196.0f;// 이름은 왼쪽 끝, 값은 오른쪽 끝에 붙인다
    constexpr float RowStagger = 0.13f;   // 줄마다 늦게 나타나는 시간

    // 크레딧 줄: 화면 높이 비율과 글자 크기
    constexpr float CreditY[] = {0.18f, 0.31f, 0.49f, 0.58f, 0.78f};
    constexpr float CreditSize[] = {1.65f, 0.85f, 0.82f, 0.65f, 0.91f};
    constexpr float CreditStagger = 0.45f;

    // 봉인 장면: 여우불 두 갈래가 빙글 돌며 가운데로 모인다
    constexpr float FoxfireGatherTime = 2.5f;
    constexpr float FoxfireTurns = 7.0f;     // 모이는 동안 도는 각도 (라디안)
    constexpr float FoxfireFadeEnd = 3.1f;
    constexpr float Pi = 3.141593f;
}

bool Ending::Prepare(ID3D11Device* device, Audio& audio)
{
    const auto folder = GetExecutableDirectory() + L"assets\\cutscenes\\";
    impact = audio.Load(L"hit_heavy.wav");
    bell = audio.Load(L"foxfire_bell.wav");
    fire = audio.Load(L"foxfire.wav");
    typing = audio.Load(L"dialogue_string.wav");

    const wchar_t* names[] = {L"매화 닌자", L"먹물 요괴 산성", L"기획 · 개발    hauras",
                              L"개발 협업    Codex     /     그래픽 제작 지원    생성형 AI",
                              L"플레이해 주셔서 감사합니다."};
    for (int i = 0; i < 5; ++i)
    {
        if (!credits[i].Prepare(device, names[i])) return false;
    }
    const wchar_t* rows[] = {L"플레이 시간", L"요괴 처치", L"사망 횟수", L"최대 콤보"};
    for (int i = 0; i < 4; ++i)
    {
        if (!labels[i].Prepare(device, rows[i])) return false;
    }
    return heading.Prepare(device, L"봉인 완수") &&
           proceed.Prepare(device, L"Space   크레딧 보기") &&
           seal.Load(device, folder + L"opening\\02-seal.png") &&
           dawn.Load(device, folder + L"ending\\dawn.png") &&
           vow.Prepare(device, L"「어머니, 이제 제 불꽃도 보탤게요.」\n두 갈래의 여우불이 벼루 위에서 한 송이 매화로 피어났다.") &&
           farewell.Prepare(device, L"「엄마, 저기 봐. 우리 집에도 불이 켜졌어.」\n꼭 쥔 구슬이 손바닥 안에서 따뜻해졌다.") &&
           next.Prepare(device, L"Space   다음");
}

void Ending::Begin(Audio& audio, ID3D11Device* device, const RunRecord& record, long long seconds)
{
    // 결과 화면 숫자는 끝난 순간의 기록으로 글자를 새로 만든다.
    wchar_t duration[48];
    swprintf_s(duration, L"%02lld:%02lld:%02lld", seconds / 3600, seconds / 60 % 60, seconds % 60);
    resultsReady = values[0].Prepare(device, duration) &&
                   values[1].Prepare(device, std::to_wstring(record.kills) + L" 마리") &&
                   values[2].Prepare(device, std::to_wstring(record.deaths) + L" 회") &&
                   values[3].Prepare(device, std::to_wstring(record.bestCombo) + L" 타");
    Reset();
    stage = Stage::LastHit;
    audio.Play(impact, 0.86f, 0.65f);
}

bool Ending::Update(float dt, bool advance, Audio& audio)
{
    // 마지막 일격 → 봉인 → 아침 → 결과 → 크레딧. 크레딧이 끝난 프레임에 true.
    time += dt;
    if (stage == Stage::LastHit)
    {
        if (time < LastHitTime) return false;
        stage = Stage::Seal;
        audio.Play(fire, 0.62f, 0.82f);
    }
    else if (stage == Stage::Results)
    {
        if (time < ResultsTime && !(advance && time > ResultsSkipAfter)) return false;
        stage = Stage::Credits;
    }
    else if (stage == Stage::Credits)
    {
        if (time < CreditTime && !(advance && time > CreditSkipAfter)) return false;
        stage = Stage::Off;
        return true;
    }
    else
    {
        // 봉인·아침 장면: Space는 글자를 다 보여 주고, 다 나왔으면 다음 장면으로.
        auto& text = stage == Stage::Seal ? vow : farewell;
        if (time < SceneTextDelay) return false;
        if (advance && !text.IsFinished())
        {
            text.RevealAll();
            return false;
        }
        text.UpdateWithSound(dt, audio, typing);
        if (!advance && time < SceneTime) return false;
        stage = stage == Stage::Seal ? Stage::Dawn : (resultsReady ? Stage::Results : Stage::Credits);
        if (stage == Stage::Dawn) audio.Play(bell, 0.55f);
    }
    time = 0;
    return false;
}

void Ending::DrawResults(SpriteRenderer& r, const Texture& white, float w, float h) const
{
    const float s = std::min(w / BaseWidth, h / BaseHeight);
    const float x = w * ResultsCenterX;
    const float y = h * ResultsCenterY;
    const float alpha = Unit(time * 3.0f);
    // 상자 가운데(x)에 맞춘 가로 띠 하나. dy·width·height는 기준 화면 픽셀.
    const auto band = [&](float dy, float width, float height, SpriteTint tint)
    {
        tint.opacity *= alpha;
        r.Draw(white, x - width * s * 0.5f, y + dy * s, width * s, height * s, false, {}, 0, tint);
    };
    band(PanelTop, PanelWidth, PanelHeight, Panel);
    band(PanelTop, PanelWidth, 3.0f, Edge);
    band(PanelBottomLine, PanelWidth, 3.0f, Edge);
    heading.Draw(r, x - heading.Width() * 0.75f * s, y - 207.0f * s, 1.5f * s, ShowAll, alpha);
    band(TopDivider, DividerWidth, 1.0f, Edge);
    for (int i = 0; i < 4; ++i)
    {
        const float opacity = Unit((time - 0.15f - i * RowStagger) * 5.0f);
        const float top = y + (RowFirst + RowGap * i) * s;
        labels[i].Draw(r, x - RowHalfWidth * s, top + 4.0f * s, 0.8f * s, ShowAll, opacity * 0.82f);
        values[i].Draw(r, x + (RowHalfWidth - values[i].Width()) * s, top, s, ShowAll, opacity);
    }
    band(BottomDivider, DividerWidth, 1.0f, Edge);
    proceed.Draw(r, x - proceed.Width() * 0.34f * s, y + 188.0f * s, 0.68f * s, ShowAll,
                 Unit((time - ResultsSkipAfter) * 4.0f));
}

void Ending::Draw(SpriteRenderer& r, const Texture& white, const Texture& ring, float w, float h) const
{
    // 화면 전체를 밤색으로 덮는다. opacity 1이면 완전히 어둡다.
    const auto shade = [&](float opacity)
    {
        SpriteTint tint = Night;
        tint.opacity = Unit(opacity);
        r.Draw(white, 0, 0, w, h, false, {}, 0, tint);
    };
    if (Dissolving())
    {
        SpriteTint flash = Flash;
        flash.opacity *= Unit(1.0f - time / LastHitFlash);
        r.Draw(white, 0, 0, w, h, false, {}, 0, flash);
        shade((time - LastHitDarken) / (LastHitTime - LastHitDarken));
        return;
    }
    const float scale = std::min(w / BaseWidth, h / BaseHeight);
    const bool sealing = stage == Stage::Seal;
    r.Draw(sealing ? seal : dawn, 0, 0, w, h);
    if (stage == Stage::Results)
    {
        DrawResults(r, white, w, h);
        shade(1.0f - time * 3.0f);
        return;
    }
    if (stage == Stage::Credits)
    {
        shade(1.0f - 0.2f * Unit(time * 1.5f));
        for (int i = 0; i < 5; ++i)
        {
            const float s = CreditSize[i] * scale;
            credits[i].Draw(r, (w - credits[i].Width() * s) * 0.5f, h * CreditY[i], s, ShowAll,
                            Unit((time - i * CreditStagger) * 2.0f));
        }
        shade(time - CreditTime + 1.0f);  // 마지막 1초 동안 어두워진다
        return;
    }
    if (sealing)
    {
        // 여우불 두 갈래가 서로 반대편에서 돌며 벼루 위로 모인다.
        r.SetAdditive(true);
        const float u = Unit(time / FoxfireGatherTime);
        for (int i = 0; i < 2; ++i)
        {
            const float angle = u * FoxfireTurns + i * Pi;
            const float x = w * (0.49f + 0.38f * (1.0f - u) * std::cos(angle));
            const float y = h * (0.39f + 0.28f * (1.0f - u) * std::sin(angle));
            const float size = scale * (52.0f + 130.0f * u);
            SpriteTint tint = Foxfire;
            tint.opacity = Unit(FoxfireFadeEnd - time);
            r.Draw(ring, x - size / 2, y - size / 2, size, size, false, {}, 0, tint);
        }
        r.SetAdditive(false);
    }
    (sealing ? vow : farewell).Draw(r, w, h, 1.0f);

    // 오른쪽 위 "Space 다음" 안내
    const float panel = (next.Width() * 0.55f + 24.0f) * scale;
    SpriteTint hintBack = Night;
    hintBack.opacity = 0.7f;
    r.Draw(white, w - panel - 12.0f * scale, 14.0f * scale, panel, 36.0f * scale, false, {}, 0, hintBack);
    next.Draw(r, w - panel, 20.0f * scale, 0.55f * scale, ShowAll, 0.9f);
    shade(1.0f - std::min(time, SceneTime - time) / SceneFade);
}
