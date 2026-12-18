#pragma once
#include <string>

struct RunRecord
{
    int kills = 0, deaths = 0, bestCombo = 0;
    int courtyard = 0, rampart = 0;
    static constexpr int Goal = 2;
    // 맵의 "hunt 이름" 줄이 가리키는 처치 수 칸. 모르는 이름이면 nullptr.
    int* HuntCount(const std::string& key)
    {
        if (key == "courtyard") return &courtyard;
        if (key == "rampart") return &rampart;
        return nullptr;
    }
    const int* HuntCount(const std::string& key) const { return const_cast<RunRecord*>(this)->HuntCount(key); }
};

struct SaveData
{
    static constexpr int CurrentVersion = 5;
    RunRecord record;
    int version = CurrentVersion;
    bool cleared = false;
    bool awakened = false;
    int foxGauge = 0;
    long long playedSeconds = 0;
    std::string mapName;
    std::string entranceDoor;
    bool shrineActivated = false;
    bool openingWatched = false;

};
