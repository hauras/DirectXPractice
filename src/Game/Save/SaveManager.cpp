#include "Game/Save/SaveManager.h"
#include "Core/Paths.h"
#include <fstream>
#include <iomanip>

SaveManager::SaveManager() : path(GetExecutableDirectory() + L"save.txt") {}

void SaveManager::SelectSlot(int index)
{
    static const wchar_t* names[] = {L"save.txt", L"save_2.txt", L"save_3.txt"};
    if (index >= 0 && index < 3)
        path = GetExecutableDirectory() + names[index];
}

bool SaveManager::Save(const SaveData& data) const
{
    // 기존 파일은 새 파일을 끝까지 기록한 후에만 교체한다.
    const std::wstring tempPath = path + L".tmp";
    std::ofstream file(tempPath.c_str());

    if (!file.is_open())
    {
        return false;
    }

    file << SaveData::CurrentVersion << '\n';
    file << std::quoted(data.mapName) << '\n';
    file << std::quoted(data.entranceDoor) << '\n';
    file << data.shrineActivated << '\n';
    file << data.openingWatched << '\n';
    file << data.playedSeconds << '\n';
    file << data.awakened << ' ' << data.foxGauge << '\n';
    file << data.cleared << '\n';
    const auto& r = data.record;
    file << r.kills << ' ' << r.deaths << ' ' << r.bestCombo << ' '
         << r.courtyard << ' ' << r.rampart << '\n';

    file.close();

    if (!file.fail() && MoveFileExW(tempPath.c_str(), path.c_str(),
                                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(tempPath.c_str());
    return false;
}

bool SaveManager::Load(SaveData& data) const
{
    std::ifstream file(path.c_str());

    if (!file.is_open())
    {
        return false;
    }

    SaveData temp;

    file >> temp.version;
    file >> std::quoted(temp.mapName);
    file >> std::quoted(temp.entranceDoor);
    file >> temp.shrineActivated;
    file >> temp.openingWatched;

    if (temp.version >= 2)
        file >> temp.playedSeconds;
    if (temp.version >= 3)
        file >> temp.awakened >> temp.foxGauge;
    if (temp.version >= 4)
        file >> temp.cleared;
    auto& r = temp.record;
    if (temp.version >= 5)
        file >> r.kills >> r.deaths >> r.bestCombo >> r.courtyard >> r.rampart;
    if (file.fail() || temp.version < 1 || temp.version > SaveData::CurrentVersion ||
        r.kills < 0 || r.deaths < 0 || r.bestCombo < 0 ||
        r.kills > 100000000 || r.deaths > 100000000 || r.bestCombo > 100000000 ||
        r.courtyard < 0 || r.courtyard > RunRecord::Goal ||
        r.rampart < 0 || r.rampart > RunRecord::Goal ||
        temp.foxGauge < 0 || temp.foxGauge > 100 || (!temp.awakened && temp.foxGauge) ||
        temp.playedSeconds < 0 || temp.playedSeconds > 3600000000LL)
    {
        return false;
    }

    file >> std::ws;
    if (!file.eof() || temp.mapName.empty())
        return false;
    data = temp;

    return true;
}

bool SaveManager::HasSave() const
{
    std::ifstream file(path.c_str());

    return file.is_open();
}

bool SaveManager::DeleteSlot() const
{
    return DeleteFileW(path.c_str()) != FALSE;
}

std::wstring SaveManager::LastSaved() const
{
    WIN32_FILE_ATTRIBUTE_DATA attributes{};
    SYSTEMTIME utc{}, local{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &attributes) ||
        !FileTimeToSystemTime(&attributes.ftLastWriteTime, &utc) ||
        !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local))
        return L"";
    wchar_t text[32];
    swprintf_s(text, L"%04d.%02d.%02d  %02d:%02d", local.wYear, local.wMonth,
               local.wDay, local.wHour, local.wMinute);
    return text;
}
