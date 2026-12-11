#pragma once
#include <Windows.h>
#include <cstddef>

// 키보드 상태. 창 메시지로 받은 키를 기억해 두었다가, 게임 코드가 물어보면 알려 준다.
class Input
{
public:
    void OnKeyDown(WPARAM key)
    {
        if (key < KeyCount)
        {
            // 키를 누르고 있으면 WM_KEYDOWN이 계속 반복해서 온다.
            // 떼어 있다가 처음 눌린 경우만 "방금 눌림"으로 센다.
            if (!keys[key])
            {
                pressed[key] = true;
            }
            keys[key] = true;
        }
    }

    void OnKeyUp(WPARAM key)
    {
        if (key < KeyCount)
        {
            keys[key] = false;
        }
    }

    // 창이 포커스를 잃으면 KEYUP 메시지가 안 올 수 있으므로 모든 키를 뗀 것으로 본다.
    void Clear()
    {
        for (std::size_t i = 0; i < KeyCount; ++i)
        {
            keys[i] = false;
            pressed[i] = false;
        }
        leftClicked = false;
        rightClicked = false;
    }

    // 프레임 끝에서 부른다. "방금 눌림"은 한 프레임 동안만 참이다.
    void EndFrame()
    {
        for (bool& key : pressed)
        {
            key = false;
        }
        leftClicked = false;
        rightClicked = false;
    }

    // key는 VK_LEFT 같은 가상 키 코드나 'A' 같은 대문자다.
    // 누르고 있는 동안 계속 참. 이동처럼 누르는 동안 계속 하는 동작에 쓴다.
    bool IsDown(int key) const
    {
        return IsValid(key) && keys[key];
    }

    // 이번 프레임에 새로 눌렸을 때만 참. 던지기처럼 한 번 누르면 한 번 하는 동작에 쓴다.
    bool WasPressed(int key) const
    {
        return IsValid(key) && pressed[key];
    }

    // 마우스가 움직이거나 클릭될 때 창 메시지에서 부른다.
    // x, y는 게임 화면 좌표다 (1280×720 기준. main이 창 좌표에서 바꿔서 넘긴다).
    void OnMouseMove(float x, float y)
    {
        mouseX = x;
        mouseY = y;
    }

    void OnLeftButtonDown()
    {
        leftClicked = true;
    }

    void OnRightButtonDown()
    {
        rightClicked = true;
    }

    // 마우스 위치 (창 안의 픽셀 좌표)
    float GetMouseX() const { return mouseX; }
    float GetMouseY() const { return mouseY; }

    // 이번 프레임에 클릭했을 때만 참. 키보드의 WasPressed와 같다.
    bool WasLeftClicked() const { return leftClicked; }
    bool WasRightClicked() const { return rightClicked; }

private:
    static constexpr std::size_t KeyCount = 256;

    static bool IsValid(int key)
    {
        return key >= 0 && static_cast<std::size_t>(key) < KeyCount;
    }

    bool keys[KeyCount] = {};
    bool pressed[KeyCount] = {};

    float mouseX = 0.0f;
    float mouseY = 0.0f;
    bool leftClicked = false;
    bool rightClicked = false;
};
