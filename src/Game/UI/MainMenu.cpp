#include "Game/UI/MainMenu.h"
#include "Game/Save/SaveManager.h"
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Graphics/SpriteRenderer.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace
{
    constexpr float Center = 268, Top = 354, Gap = 59;
    const wchar_t* RoomName(const std::string& file)
    {
        static const struct { const char* file; const wchar_t* name; } rooms[] = {
            {"stage1_room_a.txt", L"매화 숲"}, {"stage1_room_b.txt", L"산성 내부"},
            {"stage1_courtyard.txt", L"가라앉은 마당"}, {"stage1_valley.txt", L"가시 골짜기"},
            {"stage1_tower.txt", L"사슬 망루"}, {"stage1_cistern.txt", L"먹물 수로"},
            {"stage1_rampart.txt", L"달빛 성벽"}, {"stage1_lookout.txt", L"매화 망루"},
            {"stage1_tiger.txt", L"호랑이의 뜰"}, {"stage1_painter.txt", L"화공의 방"}
        };
        for (const auto& room : rooms)
            if (file == room.file) return room.name;
        return nullptr;
    }
}

bool MainMenu::Initialize(ID3D11Device* device, Audio& sound)
{
    this->device = device;
    audio = &sound;
    tick = sound.Load(L"dialogue_string.wav");
    const auto root = GetExecutableDirectory();
    std::ifstream settings((root + L"settings.txt").c_str());
    int music, effects;
    if (settings >> music >> effects && music >= 0 && music <= 10 && effects >= 0 && effects <= 10)
    {
        levels[0] = music;
        levels[1] = effects;
    }
    int preset, full, shakeValue;
    if (settings >> preset >> full >> shakeValue && preset >= 0 && preset < 4)
    {
        resolution = preset;
        fullscreen = full == 1;
        shake = shakeValue != 0;
    }
    ApplyLevels();
    const wchar_t* items[] = {L"이어하기", L"새 게임", L"설정", L"게임 종료"};
    for (int i = 0; i < 4; ++i)
        if (!home[i].Prepare(device, items[i])) return false;

    const wchar_t* pause[] = {L"계속하기",L"체크포인트 재시작",L"조작법",L"설정",L"메인 화면으로"};
    const wchar_t* opt[] = {L"배경음",L"효과음",L"창 해상도",L"전체 화면",L"화면 흔들림"};
    const wchar_t* tips[] = {
        L"A / D  이동     Space  점프 · 두 번 눌러 2단 점프",
        L"마우스 왼쪽  연속 베기     Shift  회피",
        L"마우스 오른쪽  쿠나이 투척     R  박힌 곳으로 돌진",
        L"1 · 2 · 3  쿠나이 교체     공중에서 S + 왼쪽 클릭  내려찍기",
        L"벽에서 W / S  오르내리기     Space  벽 점프",
        L"W  문 통과     여우불 사당에 다가가면 회복 및 저장",
        L"F5  저장     F9  불러오기     Esc  일시정지"};
    for (int i=0; i<5; ++i)
        if (!pauseItems[i].Prepare(device,pause[i]) || !options[i].Prepare(device,opt[i])) return false;
    for (int i=0; i<7; ++i)
        if (!guides[i].Prepare(device,tips[i])) return false;
    for (int i=0; i<4; ++i)
    {
        const int w = 960 + i*320;
        if (!resolutions[i].Prepare(device,std::to_wstring(w)+L" × "+std::to_wstring(w*9/16))) return false;
    }
    if (!Refresh()) return false;
    selected = canContinue ? 0 : 1;
    cursor = Top + selected * Gap;
    return background.Load(device, root + L"assets\\menu\\main_fortress.png") &&
        logo.Load(device, root + L"assets\\menu\\logo.png") &&
        petals.Load(device, root + L"assets\\sprites\\petal.png") &&
        glow.Load(device, root + L"assets\\sprites\\fx_glow.png") &&
        title.Prepare(device, L"먹 물   요 괴   산 성") &&
        back.Prepare(device, L"뒤로가기") && failure.Prepare(device, L"요청을 처리할 수 없습니다") &&
        pauseTitle.Prepare(device,L"일시정지") && remove.Prepare(device,L"삭제") &&
        removePrompt.Prepare(device,L"이 기록을 영구 삭제할까요?") &&
        restartPrompt.Prepare(device,L"체크포인트에서 다시 시작할까요?") &&
        returnPrompt.Prepare(device,L"진행을 저장하고 메인으로 갈까요?") &&
        notices[0].Prepare(device,L"자동 저장 완료") && notices[1].Prepare(device,L"저장 완료") &&
        notices[2].Prepare(device,L"저장 실패") &&
        optionHint.Prepare(device,L"←  →  변경     Esc  뒤로가기") &&
        deleteHint.Prepare(device,L"Del  기록 삭제     Esc  뒤로가기") &&
        toggle[0].Prepare(device,L"끄기") && toggle[1].Prepare(device,L"켜기") &&
        prompt.Prepare(device, L"기존 기록을 덮어쓸까요?") &&
        confirm[0].Prepare(device, L"취소") && confirm[1].Prepare(device, L"확인");
}

void MainMenu::ApplyLevels()
{
    audio->SetLevels(levels[0] * .1f, levels[1] * .1f);
}

void MainMenu::Open(Page next, int row)
{
    error = false;
    page = next;
    selected = row;
}

bool MainMenu::Refresh()
{
    canContinue = false;
    SaveManager saves;
    for (int i = 0; i < 3; ++i)
    {
        saves.SelectSlot(i);
        occupied[i] = saves.HasSave();
        SaveData data;
        const auto name = saves.Load(data) && data.openingWatched ? RoomName(data.mapName) : nullptr;
        usable[i] = name != nullptr;
        canContinue |= usable[i];
        const std::wstring label = L"0" + std::to_wstring(i+1) + L"     " +
            (name ? name : occupied[i] ? L"손상된 기록" : L"빈 기록") +
            (name && data.cleared ? L"   ·   클리어" : L"");
        if (name)
        {
            const long long t = data.playedSeconds;
            wchar_t duration[48];
            swprintf_s(duration,L"%02lld:%02lld:%02lld",t/3600,t/60%60,t%60);
            if (!details[i].Prepare(device, duration + std::wstring(L"     ") + saves.LastSaved())) return false;
        }
        if (!records[i].Prepare(device, label)) return false;
    }
    return true;
}

int MainMenu::WindowWidth() const { return 960 + resolution * 320; }

void MainMenu::SaveSettings() const
{
    std::ofstream out((GetExecutableDirectory()+L"settings.txt").c_str());
    out << levels[0] << ' ' << levels[1] << ' ' << resolution << ' ' << fullscreen << ' ' << shake;
}

void MainMenu::SetFullscreen(bool value)
{
    fullscreen = value;
    SaveSettings();
}

void MainMenu::Pause(bool allowRestart)
{
    paused = true;
    canRestart = allowRestart;
    Open(Page::Pause,0);
    cursor = Top;
}

void MainMenu::ReturnHome()
{
    paused = false;
    const bool ok = Refresh();
    Open(Page::Home,canContinue ? 0 : 1);
    error = !ok;
    cursor = Top + selected*Gap;
}

bool MainMenu::Question() const
{
    return page == Page::Confirm || page == Page::Remove || page == Page::Restart || page == Page::Return;
}

int MainMenu::Count() const
{
    if (Question()) return 2;
    if (page == Page::Options) return 6;
    if (page == Page::Pause) return 5;
    if (page == Page::Guide) return 1;
    return 4;
}

bool MainMenu::Enabled(int row) const
{
    if (page == Page::Home && row == 0) return canContinue;
    if (page == Page::Continue && row < 3) return usable[row];
    if (page == Page::Pause && row == 1) return canRestart;
    return true;
}

MainMenu::Action MainMenu::Update(const Input& input, float dt)
{
    time = std::fmod(time + dt, 120.f);
    cursor += (Top + selected * Gap - cursor) * (1 - std::exp(-22 * dt));
    const int count = Count();
    const int old = selected;
    const auto pressed = [&](int key, int alt){ return input.WasPressed(key) || input.WasPressed(alt); };
    const int direction = pressed(VK_DOWN,'S') - pressed(VK_UP,'W');
    const float x = input.GetMouseX(), y = input.GetMouseY();
    const int row = static_cast<int>(std::floor((y - Top) / Gap + .5f));
    const bool slots = page == Page::New || page == Page::Continue;
    const bool over = x >= 90 && x <= 446 && row >= 0 && row < count &&
                      std::abs(y - Top - row * Gap) <= 26 && Enabled(row);
    const bool click = over && input.WasLeftClicked();
    if (over && !direction && (x != mouseX || y != mouseY || click)) selected = row;
    mouseX = x;
    mouseY = y;
    if (direction)
        do { selected = (selected + direction + count) % count; } while (!Enabled(selected));
    const bool accept = click || pressed(VK_RETURN,VK_SPACE);
    const bool cancel = input.WasPressed(VK_ESCAPE) || input.WasRightClicked();
    if (selected != old || accept || cancel) audio->Play(tick,.27f,accept ? 1.32f : 1.f);
    if (page == Page::Guide)
    {
        if (cancel || accept || input.WasLeftClicked()) Open(Page::Pause,2);
        return Action::None;
    }
    if (cancel || (accept && !Question() && (slots || page==Page::Options) && selected==count-1) ||
        (Question() && accept && selected==0))
    {
        if (page == Page::Pause) return Action::Resume;
        if (page == Page::Confirm || page == Page::Remove) Open(previous,slot);
        else if (page == Page::Restart || page == Page::Return) Open(Page::Pause,page==Page::Restart ? 1 : 4);
        else if (page == Page::Options) Open(paused ? Page::Pause : Page::Home,paused ? 3 : 2);
        else if (slots) Open(Page::Home,page==Page::New || !canContinue ? 1 : 0);
        return Action::None;
    }
    if (slots && selected<3 && occupied[selected] &&
        (input.WasPressed(VK_DELETE) || (click && x>=398)))
    {
        previous = page;
        slot = selected;
        Open(Page::Remove,0);
        return Action::None;
    }
    if (page == Page::Options)
    {
        const int delta = pressed(VK_RIGHT,'D') - pressed(VK_LEFT,'A');
        if (delta || accept)
        {
            if (selected<2)
            {
                if (!delta && (!click || x<220)) return Action::None;
                int& level = levels[selected];
                level = std::max(0,std::min(10,click ? int(std::round((x-232)/16)) : level+delta));
                ApplyLevels();
                if (!click) audio->Play(tick,.4f);
            }
            else if (selected==2)
            {
                resolution = (resolution + (delta ? delta : click && x<306 ? -1 : 1) + 4)%4;
                fullscreen = false;
            }
            else if (selected==3) fullscreen = !fullscreen;
            else shake = !shake;
            SaveSettings();
        }
        return Action::None;
    }
    if (!accept) return Action::None;
    switch (page)
    {
    case Page::Home:
        if (selected==3) return Action::Quit;
        Open(selected==2 ? Page::Options : selected==0 ? Page::Continue : Page::New,0);
        while (!Enabled(selected)) ++selected;
        break;
    case Page::Pause:
        if (selected==0) return Action::Resume;
        Open(selected==1 ? Page::Restart : selected==2 ? Page::Guide :
             selected==3 ? Page::Options : Page::Return,0);
        break;
    case Page::Return: return Action::Home;
    case Page::Restart: return Action::Restart;
    case Page::Confirm: return Action::NewGame;
    case Page::Remove:
    {
        SaveManager saves;
        saves.SelectSlot(slot);
        const bool ok = saves.DeleteSlot() && Refresh();
        Open(previous,slot);
        while (!Enabled(selected)) ++selected;
        error = !ok;
        break;
    }
    case Page::Continue:
    case Page::New:
        slot = selected;
        if (page == Page::Continue) return Action::Continue;
        if (!occupied[slot]) return Action::NewGame;
        previous = page;
        Open(Page::Confirm,0);
        break;
    default: break;
    }
    return Action::None;
}

void MainMenu::Draw(SpriteRenderer& r, const Texture& white) const
{
    constexpr float Tau = 6.2831853f;
    SpriteTint ink;
    ink.cue = Cue::TitleInk;
    ink.progress = std::fmod(time,6.f)/6.f;
    r.SetSmooth(true);
    if (paused)
        r.Draw(white,0,0,1280,720,false,{},0,{.035f,.015f,.085f,1,.84f});
    else
    {
        r.Draw(background,0,0,1280,720,false,{},0,ink);
        // 깊이에 따라 낙하 속도와 꽃잎 크기를 달리한다.
        for (int i=0; i<62; ++i)
        {
            const float depth = (i%5)/4.f;
            const float phase = i*2.4f + time*Tau*(15+i%9)/120.f;
            const float fall = std::fmod(i*.618034f + time*(6+i%5)/120.f,1.f);
            const float x = std::fmod(2230+i*127.f - fall*860 + std::sin(phase)*32,1460.f)-80;
            const float y = fall*810 - 45 + 12*std::sin(phase*2);
            const float size = 7+depth*12;
            SpriteTint petal{1.f,.32f+.08f*(i%4),.67f,.74f,1.f};
            petal.opacity = (.44f+depth*.52f) * (x<490 && y<630 ? .22f : 1.f);
            const float w = size*(.28f+.72f*std::abs(std::cos(phase)));
            r.Draw(petals,x-w/2,y-size/2,w,size,false,{(i%4)*.25f,0,.25f,1},phase,petal);
        }
    }
    const auto line = [&](float x,float y,float w,float h,float alpha)
    {
        r.Draw(white,x,y,w,h,false,{},0,{1,.57f,.78f,1,alpha});
    };
    const auto label = [&](const TextRenderer& text,float x,float y,float scale,float alpha)
    {
        text.Draw(r,std::round(x-text.Width()*scale*.5f),std::round(y-22*scale),scale,512,alpha);
    };
    if (page==Page::Guide)
    {
        label(pauseItems[2],640,115,1.2f,1);
        for (int i=0;i<7;++i) label(guides[i],640,195+54.f*i,.85f,1);
        label(back,640,620,.8f,.8f);
        r.SetSmooth(false);
        return;
    }
    if (paused)
        label(pauseTitle,Center,212,1.48f,1);
    else
    {
        r.Draw(logo,53,82,430,143);
        label(title,Center,252,.72f,.93f);
    }
    line(111,252,58,1,.7f);
    line(367,252,58,1,.7f);
    const int count = Count();
    const bool slots = page==Page::New || page==Page::Continue;
    if (page==Page::Options) label(optionHint,Center,687,.54f,.78f);
    if (slots) label(deleteHint,Center,606,.56f,.82f);
    if (page!=Page::Home && page!=Page::Pause)
    {
        const auto& heading = page==Page::Remove ? removePrompt : page==Page::Restart ? restartPrompt :
            page==Page::Return ? returnPrompt : page==Page::Confirm ? prompt :
            home[page==Page::Options ? 2 : page==Page::New ? 1 : 0];
        label(heading,Center,304,.67f,.92f);
        if (page==Page::Remove || page==Page::Confirm)
            label(records[slot],Center,500,.76f,1);
    }
    r.Draw(glow,72,cursor-28,392,56,false,{},0,{.88f,.24f,.58f,1,.36f});
    for (float side : {-1.f,1.f})
    {
        const float x=Center+side*(page==Page::Options || slots || paused ? 169.f : 119.f);
        line(x+(side<0?-40:0),cursor,40,1,.76f);
        r.Draw(white,x-3,cursor-3,6,6,false,{},.7854f,{1,.66f,.8f,1,1});
    }
    for (int i=0;i<count;++i)
    {
        const float y=Top+i*Gap;
        const float opacity = !Enabled(i) ? .32f : selected==i ? 1.f : .76f;
        if (page==Page::Options && i<2)
        {
            label(options[i],176,y,.75f,opacity);
            line(232,y-1,160,3,.22f);
            line(232,y-1,16.f*levels[i],3,opacity);
            line(229+16.f*levels[i],y-7,6,15,opacity);
            continue;
        }
        if (page==Page::Options && i<5)
        {
            label(options[i],172,y,.7f,opacity);
            label(i==2 ? resolutions[resolution] : toggle[i==3 ? fullscreen : shake],312,y,.7f,opacity);
            continue;
        }
        if (slots && i<3)
        {
            label(records[i],250,y-(usable[i]?10:0),.74f,opacity);
            if (usable[i]) label(details[i],250,y+13,.51f,opacity);
            if (occupied[i] && Enabled(i)) label(remove,421,y,.57f,.92f);
            continue;
        }
        const auto& text = page==Page::Home ? home[i] : Question() ? confirm[i] :
                           page==Page::Pause ? pauseItems[i] : back;
        label(text,Center,y,page==Page::Home ? .94f : .8f,opacity);
    }
    if (error) label(failure,Center,646,.65f,1);
    r.SetSmooth(false);
}

void MainMenu::DrawNotice(SpriteRenderer& r, const Texture& white, int notice, float seconds, int tip) const
{
    r.SetSmooth(true);
    if (tip>=0 && tip<7)
    {
        const auto& text = guides[tip];
        const float width = text.Width()*.72f;
        r.Draw(white,620-width*.5f,598,width+40,43,false,{},0,{.06f,.02f,.11f,1,.87f});
        text.Draw(r,640-width*.5f,604,.72f,512,1);
    }
    if (seconds>0)
    {
        const float alpha = std::min(1.f,seconds*3);
        const auto& text = notices[notice];
        r.Draw(white,1056,28,194,44,false,{},0,{.08f,.025f,.15f,1,.84f*alpha});
        r.Draw(petals,1066,40,20,20,false,{0,0,.25f,1},seconds,{1,.55f,.74f,.72f,alpha});
        text.Draw(r,1164-text.Width()*.34f,35,.68f,512,alpha);
    }
    r.SetSmooth(false);
}
