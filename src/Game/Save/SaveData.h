#pragma once
#include <string>

struct RunRecord
{
    int kills = 0, deaths = 0, bestCombo = 0;
    int courtyard = 0, rampart = 0;
    static constexpr int Goal = 2;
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
