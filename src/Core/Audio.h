#pragma once
#include <array>
#include <random>
#include <map>
#include <string>
#include <vector>
#include <wrl/client.h>
#include <xaudio2.h>

// 효과음을 불러 두었다가 재생한다. 윈도우에 들어 있는 XAudio2를 쓴다.
//
// 효과음은 모노, 배경음은 스테레오로 44.1kHz, 16비트 PCM WAV를 쓴다.
// 형식이 같으면 재생기(소스 보이스)를 미리 몇 개 만들어 두고 돌려 쓸 수 있어서 간단하다.
// assets/sounds의 파일은 이 형식으로 바꿔서 넣는다 (assets/sounds/SOURCES.md).
//
// 소리 장치가 없거나 초기화에 실패해도 게임은 계속된다. 그때는 아무 소리도 안 난다.
class Audio
{
public:
    using SoundId = int;
    static constexpr SoundId InvalidSound = -1;

    Audio() = default;
    ~Audio();

    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    // 실패하면 false를 돌려주지만, 그래도 다른 함수는 안전하게 부를 수 있다 (소리만 안 난다).
    // COM은 main에서 이미 초기화되어 있어야 한다.
    bool Initialize();

    // assets\sounds\fileName을 불러온다. 실패하면 InvalidSound.
    SoundId Load(const wchar_t* fileName);
    bool LoadMusic(const wchar_t* fileName);
    bool PreloadMusic(const wchar_t* fileName);
    void SetMusicVolume(float volume);
    void SetLevels(float music, float effects);

    // 소리를 한 번 재생한다. 같은 소리를 겹쳐 틀어도 된다.
    // volume: 1이 원래 크기. pitch: 1이 원래 높이 (2면 한 옥타브 위, 빨라짐).
    // pitchJitter: 높이를 이만큼 위아래로 무작위로 흔든다. 연타해도 덜 지겹게 들린다.
    void Play(SoundId sound, float volume = 1.0f, float pitch = 1.0f, float pitchJitter = 0.05f);

private:
    IXAudio2SourceVoice* musicVoice = nullptr;
    float musicVolume = 0.0f;
    float musicGain = 1.f, effectGain = 1.f;
    float requestedVolume = 0.f;
    std::map<std::wstring, SoundId> loadedEffects;
    // 곡마다 버퍼와 재생 위치를 보존하고 선택한 곡만 재생한다.
    struct Track
    {
        std::vector<BYTE> samples;
        IXAudio2SourceVoice* voice = nullptr;
    };
    std::map<std::wstring, Track> tracks;
    static constexpr int VoiceCount = 16;  // 동시에 날 수 있는 소리 수

    Microsoft::WRL::ComPtr<IXAudio2> engine;
    IXAudio2MasteringVoice* masteringVoice = nullptr;
    std::array<IXAudio2SourceVoice*, VoiceCount> voices{};
    std::vector<std::vector<BYTE>> sounds;  // SoundId 번째 소리의 PCM 데이터
    std::mt19937 random{std::random_device{}()};
};
