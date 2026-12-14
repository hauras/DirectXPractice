#include "Game/Cinematics/ForestDialogue.h"
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Game/Enemies/Enemy.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float RiseDuration = 1.12f;
    constexpr float MaxDelay = .32f;
}

bool ForestDialogue::Prepare(ID3D11Device* device, Audio& audio, Audio::SoundId sound)
{
    if (!riseSheet.Load(device, GetExecutableDirectory() + L"assets\\sprites\\enemies\\ink_spawn_rise.png"))
        return false;
    spawnSound = audio.Load(L"ink_spawn.wav");
    rising = false;
    riseTime = 0.f;
    const auto folder = GetExecutableDirectory() + L"assets\\sprites\\portraits\\";
    const auto page = [&](Page& p, const wchar_t* face, const wchar_t* text)
    {
        return p.portrait.Load(device, folder + face) && p.line.Prepare(device, text);
    };
    if (!page(pages[0], L"hero_suspicious_v2.png", L"……저 수레, 매화단 표식이잖아. 다들 어디 갔지?") ||
        !page(pages[1], L"hero_surprised_v2.png", L"먹물 요괴……? 벌써 숲까지 내려온 거야?") ||
        !page(pages[2], L"hero_neutral_v2.png", L"마을로 가는 길은 여기뿐이야. 내가 막아야 해.") ||
        !name.Prepare(device, L"매화단 닌자") || !reveal.Prepare(device, L"Space   전체 보기") ||
        !advance.Prepare(device, L"Space   다음") || !finish.Prepare(device, L"Space   전투 시작"))
        return false;

    // 먹을 가로로 쓸어낸 듯 양끝에만 짧은 붓자국을 남긴다.
    constexpr int w = 560, h = 68;
    std::vector<BYTE> ink(w*h*4);
    for (int y = 0; y < h; ++y)
    {
        const int left = (y*37 + y*y*13) % 23;
        const int right = w - (y*31 + y*y*7) % 29;
        for (int x = left; x < right; ++x)
        {
            BYTE* color = &ink[(y*w+x)*4];
            color[0] = 19;
            color[1] = 11;
            color[2] = 33;
            color[3] = static_cast<BYTE>(std::min(238, 10*std::min(x-left, right-x)));
        }
    }
    if (!panel.LoadRGBA(device, w, h, ink.data()))
        return false;
    typingSound = sound;
    index = 0;
    return true;
}

void ForestDialogue::Update(const Input& input, float deltaTime, Audio& audio)
{
    if (!IsPlaying())
        return;
    if (rising)
    {
        riseTime += deltaTime;
        if (riseTime >= RiseDuration + MaxDelay)
        {
            rising = false;
            ++index;
        }
        return;
    }
    auto& line = pages[index].line;
    if (input.WasPressed(VK_SPACE))
    {
        if (!line.IsFinished())
            line.RevealAll();
        else if (index == 0)
        {
            rising = true;
            riseTime = 0.f;
            audio.Play(spawnSound, .68f);
        }
        else
            ++index;
        return;
    }
    line.UpdateWithSound(deltaTime, audio, typingSound);
}

void ForestDialogue::DrawEnemy(SpriteRenderer& renderer, const Enemy& enemy) const
{
    if (index != 0)
    {
        enemy.Draw(renderer);
        return;
    }
    if (!rising)
        return;

    // 숲 왼쪽부터 먹물이 차례로 솟고, 마지막 자세는 실제 대기 모션에 맞춘다.
    const float delay = std::min(MaxDelay, enemy.GetFeetX() * .0003f);
    const float t = (riseTime - delay) / RiseDuration;
    if (t < 0.f)
        return;
    const int frame = t < .23f ? 0 : t < .38f ? 1 : t < .52f ? 2 : t < .70f ? 3 : t < .86f ? 4 : 5;
    enemy.DrawGruntRise(renderer, riseSheet, frame);
}

void ForestDialogue::Draw(SpriteRenderer& renderer, const Texture& white, float width, float height) const
{
    if (!IsPlaying() || rising)
        return;
    const auto& page = pages[index];
    const float s = std::min(width/1280.f, height/720.f);
    const float x = (width-1120*s)*.5f;
    const float y = height-154*s;
    renderer.Draw(panel, x, y, 1120*s, 136*s);
    renderer.Draw(page.portrait, x+84*s, y-22*s, 154*s, 154*s);
    const SpriteTint plum{1.f, .56f, .76f, 1.f, .95f};
    renderer.Draw(white, x+263*s, y+31*s, 8*s, 8*s, false, {}, .7854f, plum);
    name.Draw(renderer, x+282*s, y+19*s, .72f*s, std::wstring::npos, 1);
    renderer.Draw(white, x+264*s, y+56*s, 768*s, s, false, {}, 0, plum);
    page.line.DrawLines(renderer, x+262*s, y+69*s, s, 1, false);
    const auto& hint = !page.line.IsFinished() ? reveal : (index+1 == pages.size() ? finish : advance);
    hint.Draw(renderer, x+(1032-hint.Width()*.6f)*s, y+21*s, .6f*s, std::wstring::npos, .85f);
}
