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
        for (bool& key : keys)
        {
            key = false;
        }
    }

    // key는 VK_LEFT 같은 가상 키 코드나 'A' 같은 대문자다.
    bool IsDown(int key) const
    {
        return key >= 0 && static_cast<std::size_t>(key) < KeyCount && keys[key];
    }

private:
    static constexpr std::size_t KeyCount = 256;
    bool keys[KeyCount] = {};
};
