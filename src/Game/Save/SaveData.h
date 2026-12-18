#pragma once
#include <string>

struct SaveData
{
    int version = 3;
    bool awakened = false;
    int foxGauge = 0;
    long long playedSeconds = 0;
    std::string mapName;
    std::string entranceDoor;
    bool shrineActivated = false;
    bool openingWatched = false;

};
