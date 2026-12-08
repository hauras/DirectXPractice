#pragma once
#include <Windows.h>
#include <cstdio>

inline void LogFailure(const char* step, HRESULT result)
{
    char message[256];
    sprintf_s(message, "[Graphics] %s failed (HRESULT 0x%08X)\n",
              step, static_cast<unsigned int>(result));
    fputs(message, stderr);
    OutputDebugStringA(message);
}
