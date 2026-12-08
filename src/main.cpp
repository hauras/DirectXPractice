#include <Windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <objbase.h>
#include <random>
#include "Core/Input.h"
#include "Game/Kunai.h"
#include "Game/Player.h"
#include "Game/World.h"
#include "Graphics/Renderer.h"
#include "Graphics/SpriteRenderer.h"
#include <windowsx.h>

namespace
{
    constexpr wchar_t WindowClassName[] = L"DirectXPracticeWindow";
    constexpr wchar_t WindowTitle[] = L"DirectXPractice";
    constexpr int ClientWidth = 960;
    constexpr int ClientHeight = 540;

    // 돌진이 도착한 순간의 손맛: 게임을 아주 잠깐 멈추고(히트스톱) 화면을 흔든다.
    constexpr float HitStopTime = 0.05f;
    constexpr float ShakeTime = 0.12f;
    constexpr float ShakeStrength = 4.0f;  // 처음 흔들림 크기 (픽셀). 시간이 지나며 0으로 줄어든다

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
    };

    LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        // Win32는 창에 붙인 포인터를 정수(LONG_PTR)로 돌려주므로 이 변환은 피할 수 없다.
        const auto* context = reinterpret_cast<const WindowContext*>(  // NOLINT(performance-no-int-to-ptr)
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));

        switch (message)
        {
        case WM_SIZE:
            if (context && wParam != SIZE_MINIMIZED)
            {
                context->renderer->Resize(LOWORD(lParam), HIWORD(lParam));
            }
            return 0;

        case WM_KEYDOWN:
            if (context)
            {
                context->input->OnKeyDown(wParam);
            }
            return 0;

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
                context->input->OnMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            }
            return 0;
        case WM_LBUTTONDOWN:
            if (context)
            {
                context->input->OnMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
                context->input->OnLeftButtonDown();
            }
            return 0;
        case WM_RBUTTONDOWN:
            if (context)
            {
                context->input->OnMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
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
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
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

    SpriteRenderer spriteRenderer;
    if (!spriteRenderer.Initialize(renderer.GetDevice()))
    {
        fputs("[Main] SpriteRenderer initialization failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }

    Player player;
    if (!player.Initialize(renderer.GetDevice()))
    {
        fputs("[Main] Player initialization failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }
    player.SetFeetPosition(100.0f, World::GroundY);

    Kunai kunai;
    if (!kunai.Initialize(renderer.GetDevice()))
    {
        fputs("[Main] Kunai initialization failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }

    Input input;
    WindowContext windowContext{&renderer, &input};
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&windowContext));
    ShowWindow(hwnd, SW_SHOW);

    auto previousTime = std::chrono::steady_clock::now();

    float hitStopRemaining = 0.0f;
    float shakeRemaining = 0.0f;
    std::mt19937 shakeRandom{2026};
    std::uniform_real_distribution<float> shakeDirection(-1.0f, 1.0f);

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

        if (hitStopRemaining > 0.0f)
        {
            // 멈칫하는 동안은 게임 시간을 흘리지 않는다. 화면은 그대로 그린다.
            hitStopRemaining -= deltaTime;
        }
        else
        {
            player.Update(input, deltaTime, kunai);
            kunai.Update(deltaTime);

            if (player.ConsumeImpact())
            {
                hitStopRemaining = HitStopTime;
                shakeRemaining = ShakeTime;
            }
        }
        // "방금 눌림"은 이번 프레임에서 다 썼으므로 지운다.
        input.EndFrame();

        // 흔들림은 남은 시간에 비례해 점점 약해진다. 픽셀아트라 정수 픽셀로만 흔든다.
        float shakeX = 0.0f;
        float shakeY = 0.0f;
        if (shakeRemaining > 0.0f)
        {
            const float strength = ShakeStrength * (shakeRemaining / ShakeTime);
            shakeX = std::round(shakeDirection(shakeRandom) * strength);
            shakeY = std::round(shakeDirection(shakeRandom) * strength);
            shakeRemaining -= deltaTime;
        }

        if (!renderer.BeginFrame())
        {
            exitCode = 1;
            break;
        }

        spriteRenderer.Begin(renderer.GetContext(),
                             static_cast<float>(renderer.GetBackBufferWidth()),
                             static_cast<float>(renderer.GetBackBufferHeight()));
        spriteRenderer.SetCameraOffset(shakeX, shakeY);
        player.Draw(spriteRenderer);
        kunai.Draw(spriteRenderer);  // 쿠나이가 캐릭터 앞에 보이도록 나중에 그린다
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
