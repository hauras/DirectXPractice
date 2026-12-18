#include "Game/Cinematics/PainterIntro.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>

namespace
{
    // 기준 화면 1280×720. 다른 크기에서는 이 비율로 키우거나 줄인다.
    constexpr float BaseWidth = 1280.0f;
    constexpr float BaseHeight = 720.0f;
    constexpr std::size_t ShowAll = 512;  // TextRenderer::Draw에 넘기는 "글자 전부 보이기"

    // 화공 등장 동작(poseTime)에서 멈추는 지점 (초)
    constexpr float Whisper = 1.15f;   // 벼루에서 먹이 피어오르다 첫 대사에서 멈춘다
    constexpr float Appeared = 3.24f;  // 화공이 다 나타난 자세. 나머지 대사는 여기서 읽는다
    constexpr float TitlePose = 0.36f; // 이름 뜰 때 붓을 드는 동작 길이
    constexpr float TitlePoseStart = 1.4f;
    constexpr float TitlePoseTime = 0.6f;

    // 대사
    constexpr float LineHold = 1.85f;  // 다 나온 대사를 Enter 없이 넘기기까지
    constexpr float LineFade = 0.3f;   // 넘어가기 직전 흐려지는 시간
    constexpr float NameScale = 0.68f; // 말하는 사람 이름 크기
    constexpr float NameY = 128.0f;    // 화면 아래에서 이름까지 (기준 픽셀)
    constexpr float NameYTwoLines = 172.0f;  // 두 줄 대사일 때는 더 위로
    constexpr int TwoLineIndex = 2;

    // 이름 "원혼의 화공"
    constexpr float TitleDuration = 2.0f;
    constexpr float TitleFadeOut = 0.45f;
    constexpr float StrokeSweep = 0.36f;   // 붓 자국이 오른쪽에서 왼쪽으로 지나가는 시간
    constexpr float TitleDelay = 0.14f;
    constexpr float TitleFadeIn = 0.3f;
    constexpr float TitleScale = 1.65f;

    // 카메라 확대: 벼루로 다가갔다가, 화공이 서면 물러나고, 이름이 뜰 때 조금 더 물러난다.
    constexpr float ZoomIn = 0.42f, ZoomInTime = 3.0f;
    constexpr float ZoomBack = 0.34f, ZoomBackStart = 4.5f, ZoomBackTime = 2.4f;
    constexpr float ZoomTitle = 0.08f;

    // 0~1 구간을 부드럽게 (smoothstep)
    float Ease(float x)
    {
        x = std::max(0.0f, std::min(x, 1.0f));
        return x * x * (3.0f - 2.0f * x);
    }

    // 주인공(매화단)이 말하는 줄. 나머지는 화공이다.
    bool HeroSpeaks(int line) { return line == 1 || line == 4 || line == 5; }
}

void PainterIntro::Reset()
{
    line = 0;
    elapsed = hold = titleTime = 0;
    // 지난번에 읽은 대사가 다 나온 상태로 남지 않게 처음부터 다시 친다.
    for (auto& text : lines)
    {
        text.Restart();
    }
}

bool PainterIntro::Prepare(ID3D11Device* device, Audio& audio)
{
    Reset();
    typing = audio.Load(L"dialogue_string.wav");
    rise = audio.Load(L"ink_spawn.wav");
    slash = audio.Load(L"slash_3.wav");
    seal = audio.Load(L"shield_block.wav");
    const wchar_t* script[Count] = {
        L"……그 여우의 냄새가 나는구나.",
        L"네가…… 봉인을 깨뜨린 거야?",
        L"봉인이라…… 백 년을 이 어둠 속에 가두고도,\n아직 부족하더냐.",
        L"네 어미처럼, 너도 나를 지우러 왔느냐?",
        L"……당신의 원한이 얼마나 깊은지 난 몰라.",
        L"하지만 산 아래 마을 사람들에겐 아무 죄도 없어.",
        L"그렇다면 어디…… 네 어미의 불꽃을 보여 보거라."
    };
    for (int i = 0; i < Count; ++i)
    {
        if (!lines[i].Prepare(device, script[i])) return false;
    }
    return painter.Prepare(device, L"화공") && hero.Prepare(device, L"매화단") &&
           title.Prepare(device, L"원혼의 화공") &&
           hint.Prepare(device, L"Enter  다음     Space  건너뛰기");
}

bool PainterIntro::Update(float dt, bool advance, Audio& audio, float& poseTime)
{
    // 끝나면 true. poseTime은 화공 등장 애니메이션 시간이고, 대사 중에는 멈춰 둔다.
    if (elapsed == 0) audio.Play(seal, 0.65f, 0.63f);
    elapsed += dt;
    if (line == Count)
    {
        titleTime += dt;
        poseTime = Appeared + TitlePose * Ease((titleTime - TitlePoseStart) / TitlePoseTime);
        return titleTime >= TitleDuration;
    }
    const float stop = line == 0 ? Whisper : Appeared;
    if (poseTime < stop)
    {
        poseTime = std::min(stop, poseTime + dt);
        return false;
    }
    Dialogue& text = lines[line];
    if (!text.IsFinished())
    {
        if (advance) text.RevealAll();
        else text.UpdateWithSound(dt, audio, typing);
        return false;
    }
    hold += dt;
    if (advance || hold >= LineHold)
    {
        hold = 0;
        ++line;
        if (line == 1) audio.Play(rise, 0.7f, 0.73f);       // 화공이 몸을 일으킨다
        if (line == Count) audio.Play(slash, 0.76f, 0.7f);  // 이름 붓 자국
    }
    return false;
}

float PainterIntro::Zoom() const
{
    return 1.0f + ZoomIn * Ease(elapsed / ZoomInTime)
                - ZoomBack * Ease((elapsed - ZoomBackStart) / ZoomBackTime)
                - ZoomTitle * Ease(titleTime / TitleDuration);
}

void PainterIntro::Draw(SpriteRenderer& r, const Texture& stroke, float w, float h) const
{
    const float scale = std::min(w / BaseWidth, h / BaseHeight);
    if (line == Count)
    {
        // 붓 자국이 지나간 자리에 이름이 뜬다.
        const float alpha = Ease((TitleDuration - titleTime) / TitleFadeOut);
        const float sweep = Ease(titleTime / StrokeSweep);
        const SpriteTint ink{1.0f, 1.0f, 1.0f, 0.0f, alpha};
        r.Draw(stroke, w * (0.65f - 0.55f * sweep), h * 0.15f, w * 0.8f, h * 0.27f,
               false, {0, 0, 0.25f, 1}, -0.045f, ink);
        const float size = TitleScale * scale;
        title.Draw(r, (w - title.Width() * size) * 0.5f, h * 0.22f, size, ShowAll,
                   alpha * Ease((titleTime - TitleDelay) / TitleFadeIn));
        return;
    }
    hint.Draw(r, w - (0.55f * hint.Width() + 24.0f) * scale, 20.0f * scale, 0.55f * scale, ShowAll, 0.8f);
    if (!lines[line].Started()) return;
    const auto& speaker = HeroSpeaks(line) ? hero : painter;
    const float alpha = Ease((LineHold - hold) / LineFade);
    lines[line].Draw(r, w, h, alpha);
    const float nameY = line == TwoLineIndex ? NameYTwoLines : NameY;
    speaker.Draw(r, (w - speaker.Width() * NameScale * scale) * 0.5f, h - nameY * scale,
                 NameScale * scale, ShowAll, alpha);
}
