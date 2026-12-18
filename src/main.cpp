#include <Windows.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <objbase.h>
#include <windowsx.h>
#include "Core/Audio.h"
#include "Core/Input.h"
#include "Core/ResourceIds.h"
#include "Game/Game.h"
#include "Graphics/Renderer.h"
#include "Graphics/SpriteRenderer.h"

// main = 엔진 쪽 일: 창·그래픽·소리 장치를 만들고, 창 메시지를 처리하고, 매 프레임 시간을 잰다.
// 게임 내용(맵·주인공·적·판정·카메라)은 전부 Game/Game.cpp에 있다.

namespace
{
    constexpr wchar_t WindowClassName[] = L"DirectXPracticeWindow";
    constexpr wchar_t WindowTitle[] = L"DirectXPractice";
    // 게임 화면 크기 (고정). 창이 커지면 이 화면을 통째로 키워 보여 준다 (Renderer::SetGameSize).
    // 카메라·UI·캐릭터 크기는 모두 이 크기를 기준으로 정한다. 처음 창도 이 크기로 연다.
    constexpr int ClientWidth = 1280;
    constexpr int ClientHeight = 720;
    constexpr int FullscreenKey = VK_F11;  // 전체화면 ↔ 창 (Alt+Enter도 됨)

    // 이 스레드에서 COM을 켜고(WIC에 필요), 범위를 벗어날 때 자동으로 끈다.
    struct ComScope
    {
        HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

        ComScope() = default;
        ~ComScope()
        {
            if (SUCCEEDED(result))
            {
                CoUninitialize();
            }
        }

        // 복사하면 CoUninitialize가 두 번 불리므로 복사·이동을 막는다.
        ComScope(const ComScope&) = delete;
        ComScope& operator=(const ComScope&) = delete;
        ComScope(ComScope&&) = delete;
        ComScope& operator=(ComScope&&) = delete;
    };

    // WndProc가 창 메시지를 넘겨줄 곳. 창의 GWLP_USERDATA에 이 구조체의 주소를 붙여 둔다.
    struct WindowContext
    {
        Renderer* renderer = nullptr;
        Input* input = nullptr;
        Game* game = nullptr;
    };

    // 마우스 창 좌표를 게임 화면 좌표로 바꿔서 넘긴다 (창이 커지거나 검은 띠가 있어도 조준이 맞게).
    void MoveMouse(const WindowContext& context, LPARAM lParam)
    {
        float gameX = 0.0f;
        float gameY = 0.0f;
        context.renderer->WindowToGame(static_cast<float>(GET_X_LPARAM(lParam)),
                                       static_cast<float>(GET_Y_LPARAM(lParam)), gameX, gameY);
        context.input->OnMouseMove(gameX, gameY);
    }

    // 전체화면: 테두리 없는 창을 모니터 크기로 띄운다 (진짜 전체화면 모드보다 창 전환이 빠르고 안전하다).
    // 돌아올 때를 위해 원래 창 모양·위치를 기억해 둔다.
    bool isFullscreen = false;
    WINDOWPLACEMENT savedPlacement{sizeof(WINDOWPLACEMENT)};

    void ToggleFullscreen(HWND hwnd)
    {
        const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
        if (!isFullscreen)
        {
            MONITORINFO monitor{sizeof(MONITORINFO)};
            if (!GetWindowPlacement(hwnd, &savedPlacement) ||
                !GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor))
            {
                return;
            }
            SetWindowLongPtrW(hwnd, GWL_STYLE, (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
            const RECT& area = monitor.rcMonitor;
            SetWindowPos(hwnd, HWND_TOP, area.left, area.top, area.right - area.left, area.bottom - area.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            isFullscreen = true;
        }
        else
        {
            SetWindowLongPtrW(hwnd, GWL_STYLE, (style & ~WS_POPUP) | WS_OVERLAPPEDWINDOW);
            SetWindowPlacement(hwnd, &savedPlacement);
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            isFullscreen = false;
        }
    }

    void ApplyDisplay(HWND hwnd, Game& game, int& appliedWidth)
    {
        if (isFullscreen && !game.Fullscreen())
            ToggleFullscreen(hwnd);
        if (!isFullscreen && appliedWidth != game.WindowWidth())
        {
            if (IsZoomed(hwnd)) ShowWindow(hwnd, SW_RESTORE);
            RECT rect{0,0,game.WindowWidth(),game.WindowWidth()*9/16};
            MONITORINFO monitor{sizeof(MONITORINFO)};
            if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor) &&
                AdjustWindowRectEx(&rect, static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_STYLE)),
                                   FALSE, static_cast<DWORD>(GetWindowLongPtrW(hwnd,GWL_EXSTYLE))))
            {
                const RECT& area = monitor.rcWork;
                const int w = rect.right - rect.left, h = rect.bottom - rect.top;
                const int x = (area.left + area.right - w)/2;
                const int y = std::max<int>(area.top,(area.top + area.bottom - h)/2);
                if (SetWindowPos(hwnd,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE))
                    appliedWidth = game.WindowWidth();
            }
        }
        if (!isFullscreen && game.Fullscreen())
            ToggleFullscreen(hwnd);
    }

    LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        // Win32는 창에 붙인 포인터를 정수(LONG_PTR)로 돌려주므로 이 변환은 피할 수 없다.
        const auto* context = reinterpret_cast<const WindowContext*>(  // NOLINT(performance-no-int-to-ptr)
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));

        switch (message)
        {
        case WM_GETMINMAXINFO:
        {
            // 최대 프리셋의 클라이언트 영역에 제목 표시줄과 창 테두리까지 허용한다.
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            RECT outer{0,0,1920,1080};
            AdjustWindowRect(&outer, WS_OVERLAPPEDWINDOW, FALSE);
            info->ptMaxTrackSize.x = std::max(info->ptMaxTrackSize.x, outer.right - outer.left);
            info->ptMaxTrackSize.y = std::max(info->ptMaxTrackSize.y, outer.bottom - outer.top);
            return 0;
        }
        case WM_SIZE:
            if (context && wParam != SIZE_MINIMIZED)
            {
                context->renderer->Resize(LOWORD(lParam), HIWORD(lParam));
            }
            return 0;

        case WM_KEYDOWN:
            if (wParam == FullscreenKey && (lParam & (1 << 30)) == 0)  // 꾹 누를 때 반복은 무시
            {
                ToggleFullscreen(hwnd);
                if (context) context->game->SetFullscreen(isFullscreen);
                return 0;
            }
            if (context)
            {
                context->input->OnKeyDown(wParam);
            }
            return 0;

        case WM_SYSKEYDOWN:
            // Alt+Enter: 전체화면 ↔ 창
            if (wParam == VK_RETURN && (lParam & (1 << 29)) != 0 && (lParam & (1 << 30)) == 0)
            {
                ToggleFullscreen(hwnd);
                if (context) context->game->SetFullscreen(isFullscreen);
                return 0;
            }
            return DefWindowProcW(hwnd, message, wParam, lParam);

        case WM_KEYUP:
            if (context)
            {
                context->input->OnKeyUp(wParam);
            }
            return 0;

        case WM_KILLFOCUS:
            if (context)
            {
                context->input->Clear();
            }
            return 0;
        case WM_MOUSEMOVE:
            if (context)
            {
                MoveMouse(*context, lParam);
            }
            return 0;
        case WM_LBUTTONDOWN:
            if (context)
            {
                MoveMouse(*context, lParam);
                context->input->OnLeftButtonDown();
            }
            return 0;
        case WM_RBUTTONDOWN:
            if (context)
            {
                MoveMouse(*context, lParam);
                context->input->OnRightButtonDown();
            }
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, message, wParam, lParam);
        }
    }

    HWND CreateMainWindow(HINSTANCE instance)
    {
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.style = CS_HREDRAW | CS_VREDRAW;
        windowClass.lpfnWndProc = WndProc;
        windowClass.hInstance = instance;
        windowClass.hCursor = LoadCursorW(instance, MAKEINTRESOURCEW(IDC_KUNAI_CURSOR));
        if (!windowClass.hCursor)
        {
            windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        }
        windowClass.lpszClassName = WindowClassName;

        if (RegisterClassExW(&windowClass) == 0)
        {
            fprintf(stderr, "[Main] RegisterClassExW failed (error %lu)\n", GetLastError());
            return nullptr;
        }

        constexpr DWORD style = WS_OVERLAPPEDWINDOW;
        RECT windowRect{0, 0, ClientWidth, ClientHeight};
        AdjustWindowRect(&windowRect, style, FALSE);

        const HWND hwnd = CreateWindowExW(
            0, WindowClassName, WindowTitle, style,
            CW_USEDEFAULT, CW_USEDEFAULT,
            windowRect.right - windowRect.left,
            windowRect.bottom - windowRect.top,
            nullptr, nullptr, instance, nullptr);

        if (hwnd == nullptr)
        {
            fprintf(stderr, "[Main] CreateWindowExW failed (error %lu)\n", GetLastError());
        }
        return hwnd;
    }
}

int main()
{
    const ComScope com;
    if (FAILED(com.result))
    {
        fprintf(stderr, "[Main] CoInitializeEx failed (HRESULT 0x%08X)\n",
                static_cast<unsigned int>(com.result));
        return 1;
    }

    const HINSTANCE instance = GetModuleHandleW(nullptr);

    const HWND hwnd = CreateMainWindow(instance);
    if (hwnd == nullptr)
    {
        return 1;
    }

    Renderer renderer;
    if (!renderer.Initialize(hwnd))
    {
        fputs("[Main] Renderer initialization failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }
    renderer.SetGameSize(static_cast<float>(ClientWidth), static_cast<float>(ClientHeight));

    SpriteRenderer spriteRenderer;
    if (!spriteRenderer.Initialize(renderer.GetDevice()))
    {
        fputs("[Main] SpriteRenderer initialization failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }

    // 효과음. 소리 장치가 없어도 게임은 계속한다 (소리만 안 난다).
    // Game이 이걸 가리키므로 Game보다 먼저 만든다 (그래서 Game보다 나중에 지워진다).
    Audio audio;
    audio.Initialize();

    Game game;
    if (!game.Initialize(renderer.GetDevice(), audio,
                         static_cast<float>(ClientWidth), static_cast<float>(ClientHeight)))
    {
        DestroyWindow(hwnd);
        return 1;
    }

    Input input;
    WindowContext windowContext{&renderer, &input, &game};
    int appliedWidth = ClientWidth;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&windowContext));
    ShowWindow(hwnd, SW_SHOW);

    auto previousTime = std::chrono::steady_clock::now();
    int exitCode = 0;
    bool running = true;
    MSG message{};

    while (running)
    {
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
            {
                exitCode = static_cast<int>(message.wParam);
                running = false;
                break;
            }

            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        if (!running)
        {
            break;
        }

        const auto currentTime = std::chrono::steady_clock::now();
        float deltaTime = std::chrono::duration<float>(currentTime - previousTime).count();
        previousTime = currentTime;

        // 창을 끌거나 디버거로 멈췄다 돌아와도 순간이동하지 않게 최대 0.1초로 자른다.
        deltaTime = std::min(deltaTime, 0.1f);

        // 게임은 창 크기와 상관없이 늘 고정 크기 화면에 그린다 (키우는 건 Renderer의 뷰포트가 한다).
        constexpr float screenWidth = static_cast<float>(ClientWidth);
        constexpr float screenHeight = static_cast<float>(ClientHeight);

        game.Update(input, deltaTime, screenWidth, screenHeight);
        ApplyDisplay(hwnd, game, appliedWidth);
        // "방금 눌림"은 이번 프레임에서 다 썼으므로 지운다.
        input.EndFrame();

        if (!renderer.BeginFrame())
        {
            exitCode = 1;
            break;
        }

        spriteRenderer.Begin(renderer.GetContext(), screenWidth, screenHeight);
        game.Draw(spriteRenderer);
        spriteRenderer.End();

        if (!renderer.EndFrame())
        {
            exitCode = 1;
            break;
        }
    }

    SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
    if (IsWindow(hwnd))
    {
        DestroyWindow(hwnd);
    }
    return exitCode;
}
