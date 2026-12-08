#pragma once
#include <Windows.h>
#include <string>

// Folder that contains the running .exe, with a trailing backslash.
// Shaders and assets are copied next to the .exe at build time.
inline std::wstring GetExecutableDirectory()
{
    std::wstring path(MAX_PATH, L'\0');
    while (true)
    {
        const DWORD length = GetModuleFileNameW(
            nullptr, &path[0], static_cast<DWORD>(path.size()));
        if (length == 0)
        {
            return {};
        }
        if (length < path.size())
        {
            path.resize(length);
            break;
        }
        path.resize(path.size() * 2);
    }

    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash + 1);
}
