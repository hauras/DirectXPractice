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
    constexpr int ClientWidth = 1280;
    constexpr int ClientHeight = 720;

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

    SpriteRenderer spriteRenderer;
    if (!spriteRenderer.Initialize(renderer.GetDevice()))
    {
        fputs("[Main] SpriteRenderer initialization failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }

    // 효과음. 소리 장치가 없어도 게임은 계속한다 (소리만 안 난다).
    // Game이 이걸 가리키므로 Game보다 먼저 만든다 (나중에 없어진다).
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
    WindowContext windowContext{&renderer, &input};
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

        const float screenWidth = static_cast<float>(renderer.GetBackBufferWidth());
        const float screenHeight = static_cast<float>(renderer.GetBackBufferHeight());

        game.Update(input, deltaTime, screenWidth, screenHeight);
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
