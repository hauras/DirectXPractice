#pragma once
#include "Game/Save/SaveData.h"

class SaveManager
{
public:
    SaveManager();
    void SelectSlot(int index);
    bool Save(const SaveData& data) const;
    bool Load(SaveData& data) const;
    bool HasSave() const;
    bool DeleteSlot() const;
    std::wstring LastSaved() const;

private:
    std::wstring path;
};
