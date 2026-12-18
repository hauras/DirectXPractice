#pragma once
#include "Graphics/TextRenderer.h"
#include "Core/Audio.h"

class Input;

class MainMenu
{
public:
    enum class Action { None, NewGame, Continue, Quit, Resume, Restart, Home };
    void Pause(bool canRestart);
    void ReturnHome();
    bool Fullscreen() const { return fullscreen; }
    void SetFullscreen(bool value);
    int WindowWidth() const;
    bool ShakeEnabled() const { return shake; }
    void DrawNotice(SpriteRenderer& renderer, const Texture& white, int notice, float seconds, int tip) const;
    bool Initialize(ID3D11Device* device, Audio& sound);
    Action Update(const Input& input, float dt);
    void Draw(SpriteRenderer& renderer, const Texture& white) const;
    int Slot() const { return slot; }
    void ShowError() { error = true; }

private:
    enum class Page { Home, New, Continue, Options, Confirm, Pause, Guide, Remove, Restart, Return };
    bool Question() const;
    int Count() const;
    bool Refresh();
    void SaveSettings() const;
    ID3D11Device* device = nullptr;
    bool paused = false, canRestart = false, fullscreen = false, shake = true;
    int resolution = 1;
    Page previous = Page::Home;
    Page page = Page::Home;
    void Open(Page next, int row);
    bool Enabled(int row) const;
    void ApplyLevels();
    Texture background, logo, petals, glow;
    TextRenderer title, home[4], records[3], details[3], options[5], back, confirm[2], prompt, failure;
    TextRenderer pauseTitle, pauseItems[5], guides[7], notices[3], resolutions[4], toggle[2];
    TextRenderer remove, removePrompt, restartPrompt, returnPrompt, optionHint, deleteHint;
    bool occupied[3]{}, usable[3]{};
    bool canContinue = false, error = false;
    int selected = 0, slot = 0;
    int levels[2] = {10,10};
    float time = 0, cursor = 0, mouseX = 0, mouseY = 0;
    Audio* audio = nullptr;
    Audio::SoundId tick = Audio::InvalidSound;
};
