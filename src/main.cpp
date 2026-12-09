#include <Windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <objbase.h>
#include <random>
#include "Core/Audio.h"
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Core/ResourceIds.h"
#include "Game/Kunai.h"
#include "Game/Level.h"
#include "Game/Player.h"
#include "Graphics/Renderer.h"
#include "Graphics/SpriteRenderer.h"
#include <windowsx.h>

#include "Game/Enemy.h"
#include "Game/PlumBurst.h"
#include "Game/StaminaBar.h"

namespace
{
    constexpr wchar_t WindowClassName[] = L"DirectXPracticeWindow";
    constexpr wchar_t WindowTitle[] = L"DirectXPractice";
    constexpr int ClientWidth = 1280;
    constexpr int ClientHeight = 720;

    // 돌진이 도착한 순간의 손맛: 게임을 아주 잠깐 멈추고(히트스톱) 화면을 흔든다.
    constexpr float HitStopTime = 0.05f;
    constexpr float ShakeTime = 0.12f;
    constexpr float ShakeStrength = 4.0f;  // 처음 흔들림 크기 (픽셀). 시간이 지나며 0으로 줄어든다

    // 칼이 적에게 맞은 순간 (타 = 0, 1, 2). 1·2타는 살짝 멈칫만, 3타는 더 길게 멈추고 약하게 흔든다.
    constexpr float AttackHitStop[3] = {0.03f, 0.03f, 0.06f};
    constexpr float AttackShake[3] = {0.0f, 0.0f, 0.07f};  // 흔들림 시간. ShakeTime보다 짧을수록 약하게 시작한다
    // 평타로 매화 표식을 터뜨렸을 때 (터진 표식 수 = 칸 번호, 0칸은 안 씀).
    // 흔들림 세기는 남은 시간 / ShakeTime에 비례하므로, ShakeTime(0.12)보다 길면 처음 흔들림이 더 크다.
    constexpr float BurstHitStop[4] = {0.0f, 0.07f, 0.10f, 0.16f};
    constexpr float BurstShake[4] = {0.0f, 0.12f, 0.18f, 0.30f};  // 약 4px, 6px, 10px로 시작

    // 스태미나가 차는 양 (최대 100). 가만히 있으면 안 차고, 잘 싸워야 찬다.
    constexpr float StaminaPerHit = 4.0f;    // 평타가 맞을 때마다
    constexpr float StaminaPerMark = 12.0f;  // 터뜨린 표식 1개마다 (3개면 36)

    // 카메라: 캐릭터를 부드럽게 따라간다. 값이 클수록 빨리 따라붙는다.
    constexpr float CameraFollow = 10.0f;
    constexpr float CameraFeetRatio = 0.65f;  // 발이 화면 위에서부터 이 비율 높이에 오게 한다

    float ClampCamera(float value, float levelSize, float screenSize)
    {
        // 스테이지 밖이 보이지 않게 자른다. 스테이지가 화면보다 작으면 0에 둔다.
        return std::max(0.0f, std::min(value, levelSize - screenSize));
    }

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

    Level level;
    if (!level.Load(renderer.GetDevice(), GetExecutableDirectory() + L"assets\\levels\\stage1.txt"))
    {
        fputs("[Main] Level load failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }

    // 효과음. 소리 장치가 없어도 게임은 계속한다 (소리만 안 난다).
    // Player가 이걸 가리키므로 Player보다 먼저 만든다 (나중에 없어진다).
    Audio audio;
    audio.Initialize();

    Player player;
    if (!player.Initialize(renderer.GetDevice(), audio))
    {
        fputs("[Main] Player initialization failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }
    player.SetLevel(&level);
    player.SetFeetPosition(level.GetStartX(), level.GetStartY());

    //적 생성
    Enemy enemy;
    if (!enemy.Initialize(renderer.GetDevice(), audio))
    {
        fputs("[Main] enemy initialization failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }
    enemy.SetLevel(&level);  // 없으면 벽·바닥을 모른다 (중력·충돌이 안 걸림)
    enemy.SetFeetPosition(level.GetStartX() + 300.0f, level.GetStartY());

    // 매화 표식이 터지는 빛. 주인공보다 나중에 그려야 가려지지 않아서 main이 갖는다.
    StaminaBar stamina;
    if (!stamina.Initialize(renderer.GetDevice()))
    {
        fputs("[Main] stamina bar initialization failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }

    PlumBurst plumBurst;
    if (!plumBurst.Initialize(renderer.GetDevice()))
    {
        fputs("[Main] plum burst initialization failed.\n", stderr);
        DestroyWindow(hwnd);
        return 1;
    }

    //수리검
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

    // 화면 왼쪽 위의 세계 좌표. 처음엔 캐릭터 위치에 바로 맞춘다.
    float cameraX = ClampCamera(player.GetFeetX() - ClientWidth * 0.5f, level.GetWidth(), ClientWidth);
    float cameraY = ClampCamera(player.GetFeetY() - ClientHeight * CameraFeetRatio, level.GetHeight(), ClientHeight);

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
            player.SetCamera(cameraX, cameraY);
            player.Update(input, deltaTime, kunai);
            // 적을 먼저 움직여야, 적에게 박힌 쿠나이가 이번 프레임의 적 위치를 따라간다.
            enemy.Update(deltaTime);
            plumBurst.Update(deltaTime);
            stamina.Update(deltaTime);
            kunai.Update(deltaTime, level, enemy);

            // 몸끼리 서로 뚫고 지나가지 않게, 주인공과 겹친 적을 옆으로 밀어낸다.
            // 돌진 중에는 하지 않는다 (적 너머로 날아가는 돌진이 적을 끌고 가 버린다).
            if (!player.IsDashing())
            {
                enemy.PushOutOf(player.GetFeetX() - player.GetBodyHalfWidth(),
                                player.GetFeetY() - player.GetBodyHeight(),
                                player.GetFeetX() + player.GetBodyHalfWidth(), player.GetFeetY());
            }

            // 칼이 맞는 칸이 됐으면, 칼 상자가 적의 몸과 겹치는지 본다.
            Player::AttackBox attackBox;
            if (player.ConsumeAttackBox(attackBox) &&
                enemy.Overlaps(attackBox.left, attackBox.top, attackBox.right, attackBox.bottom))
            {
                const int popped = enemy.TakeHit(attackBox.hit, player.GetFeetX());
                stamina.Add(StaminaPerHit + StaminaPerMark * popped);
                hitStopRemaining = std::max(hitStopRemaining, AttackHitStop[attackBox.hit]);
                shakeRemaining = std::max(shakeRemaining, AttackShake[attackBox.hit]);
                // 평타로 표식을 터뜨렸으면 터진 수만큼 더 길게 멈추고 세게 흔든다. 3개는 확 세게.
                if (popped > 0)
                {
                    hitStopRemaining = std::max(hitStopRemaining, BurstHitStop[popped]);
                    shakeRemaining = std::max(shakeRemaining, BurstShake[popped]);
                    // 적 몸 가운데쯤에서 터진다.
                    plumBurst.Spawn(enemy.GetFeetX(), enemy.GetFeetY() - enemy.GetBodyHeight() * 0.55f, popped);
                }
            }
            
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

        // 카메라는 캐릭터 쪽으로 남은 거리의 일정 비율씩 다가간다. 빠른 돌진 뒤에도 부드럽게 따라붙는다.
        const float screenWidth = static_cast<float>(renderer.GetBackBufferWidth());
        const float screenHeight = static_cast<float>(renderer.GetBackBufferHeight());
        const float cameraTargetX = ClampCamera(player.GetFeetX() - screenWidth * 0.5f,
                                                level.GetWidth(), screenWidth);
        const float cameraTargetY = ClampCamera(player.GetFeetY() - screenHeight * CameraFeetRatio,
                                                level.GetHeight(), screenHeight);
        const float follow = std::min(1.0f, CameraFollow * deltaTime);
        cameraX += (cameraTargetX - cameraX) * follow;
        cameraY += (cameraTargetY - cameraY) * follow;

        if (!renderer.BeginFrame())
        {
            exitCode = 1;
            break;
        }

        spriteRenderer.Begin(renderer.GetContext(), screenWidth, screenHeight);
        // 세계 좌표 - 카메라 = 화면 좌표. 픽셀아트가 흔들리지 않게 정수 픽셀로 맞춘다.
        spriteRenderer.SetCameraOffset(std::round(-cameraX) + shakeX, std::round(-cameraY) + shakeY);
        level.Draw(spriteRenderer, cameraX, cameraY, screenWidth, screenHeight);
        enemy.Draw(spriteRenderer);
        player.Draw(spriteRenderer);
        kunai.Draw(spriteRenderer);  // 쿠나이가 캐릭터 앞에 보이도록 나중에 그린다
        plumBurst.Draw(spriteRenderer);  // 터지는 빛은 맨 위에

        // 화면에 붙어 있는 UI는 카메라·흔들림을 타지 않게 오프셋을 0으로 두고 그린다.
        spriteRenderer.SetCameraOffset(0.0f, 0.0f);
        stamina.Draw(spriteRenderer);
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
