#include "Core/Audio.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <utility>
#include <string>
#include "Core/Paths.h"

#pragma comment(lib, "xaudio2.lib")

namespace
{
    constexpr WORD EffectChannels = 1;
    constexpr WORD MusicChannels = 2;
    constexpr DWORD SampleRate = 44100;
    constexpr WORD BitsPerSample = 16;

    WAVEFORMATEX MakeFormat(WORD channels)
    {
        WAVEFORMATEX format{};
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = channels;
        format.nSamplesPerSec = SampleRate;
        format.wBitsPerSample = BitsPerSample;
        format.nBlockAlign = static_cast<WORD>(channels * BitsPerSample / 8);
        format.nAvgBytesPerSec = SampleRate * format.nBlockAlign;
        return format;
    }

    std::uint32_t ReadU32(const BYTE* p)
    {
        return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
    }

    std::uint16_t ReadU16(const BYTE* p)
    {
        return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
    }
}

Audio::~Audio()
{
    for (auto& entry : tracks)
        if (entry.second.voice)
            entry.second.voice->DestroyVoice();
    // 재생기를 먼저 없애야 소리 데이터(sounds)를 읽는 도중에 지워지지 않는다.
    for (IXAudio2SourceVoice*& voice : voices)
    {
        if (voice)
        {
            voice->DestroyVoice();
            voice = nullptr;
        }
    }
    if (masteringVoice)
    {
        masteringVoice->DestroyVoice();
        masteringVoice = nullptr;
    }
    engine.Reset();
}

bool Audio::Initialize()
{
    HRESULT result = XAudio2Create(engine.GetAddressOf(), 0, XAUDIO2_DEFAULT_PROCESSOR);
    if (FAILED(result))
    {
        fprintf(stderr, "[Audio] XAudio2Create failed (HRESULT 0x%08X). No sound.\n",
                static_cast<unsigned>(result));
        engine.Reset();
        return false;
    }

    // 스피커로 나가는 마지막 출구. 소리 장치가 없으면 여기서 실패한다.
    result = engine->CreateMasteringVoice(&masteringVoice);
    if (FAILED(result))
    {
        fprintf(stderr, "[Audio] CreateMasteringVoice failed (HRESULT 0x%08X). No sound.\n",
                static_cast<unsigned>(result));
        engine.Reset();
        return false;
    }

    // 형식이 모두 같으므로 재생기를 미리 만들어 켜 둔다. 재생은 데이터를 넣기만 하면 된다.
    const WAVEFORMATEX format = MakeFormat(EffectChannels);
    for (IXAudio2SourceVoice*& voice : voices)
    {
        result = engine->CreateSourceVoice(&voice, &format);
        if (FAILED(result))
        {
            fprintf(stderr, "[Audio] CreateSourceVoice failed (HRESULT 0x%08X).\n",
                    static_cast<unsigned>(result));
            voice = nullptr;
            continue;
        }
        voice->Start();
    }
    return true;
}

static bool ReadWave(const wchar_t* fileName, WORD expectedChannels, std::vector<BYTE>& samples)
{
    const std::wstring path = GetExecutableDirectory() + L"assets\\sounds\\" + fileName;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
    {
        fprintf(stderr, "[Audio] Failed to open %ls.\n", fileName);
        return false;
    }
    const std::streamoff length = file.tellg();
    if (length <= 0 || length > XAUDIO2_MAX_BUFFER_BYTES)
        return false;
    std::vector<BYTE> bytes(static_cast<size_t>(length));
    if (!file.seekg(0).read(reinterpret_cast<char*>(bytes.data()), length))
        return false;

    // WAV 파일: "RIFF" 머리 뒤에 "fmt "(형식)와 "data"(소리) 덩어리가 이어진다.
    // 그 사이에 다른 덩어리(LIST 등)가 끼어 있을 수 있으므로 하나씩 건너뛰며 찾는다.
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) != 0 ||
        std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
    {
        fprintf(stderr, "[Audio] %ls is not a WAV file.\n", fileName);
        return false;
    }

    bool formatOk = false;
    const BYTE* data = nullptr;
    std::uint32_t dataSize = 0;
    std::size_t offset = 12;
    while (offset + 8 <= bytes.size())
    {
        const BYTE* chunk = bytes.data() + offset;
        const std::uint32_t size = ReadU32(chunk + 4);
        const BYTE* body = chunk + 8;
        if (offset + 8 + size > bytes.size())
        {
            break;  // 덩어리 크기가 파일보다 크면 깨진 파일
        }

        if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16)
        {
            const WORD tag = ReadU16(body);
            const WORD channels = ReadU16(body + 2);
            const DWORD rate = ReadU32(body + 4);
            const WORD bits = ReadU16(body + 14);
            formatOk = tag == WAVE_FORMAT_PCM && channels == expectedChannels &&
                       rate == SampleRate && bits == BitsPerSample;
            if (!formatOk)
            {
                fprintf(stderr, "[Audio] %ls must be %u ch 44100Hz 16-bit PCM "
                        "(got tag %u, %u ch, %lu Hz, %u bit).\n",
                        fileName, expectedChannels, tag, channels, static_cast<unsigned long>(rate), bits);
                return false;
            }
        }
        else if (std::memcmp(chunk, "data", 4) == 0)
        {
            data = body;
            dataSize = size;
        }

        // 덩어리 크기가 홀수면 1바이트를 채워 두므로 짝수로 맞춰 건너뛴다.
        offset += 8 + size + (size & 1);
    }

    if (!formatOk || !data || dataSize == 0 || dataSize % MakeFormat(expectedChannels).nBlockAlign != 0)
    {
        fprintf(stderr, "[Audio] %ls has no usable fmt/data chunk.\n", fileName);
        return false;
    }

    samples.assign(data, data + dataSize);
    return true;
}

Audio::SoundId Audio::Load(const wchar_t* fileName)
{
    const auto existing = loadedEffects.find(fileName);
    if (existing != loadedEffects.end())
        return existing->second;
    std::vector<BYTE> samples;
    if (!ReadWave(fileName, EffectChannels, samples))
        return InvalidSound;
    sounds.push_back(std::move(samples));
    return loadedEffects[fileName] = static_cast<SoundId>(sounds.size() - 1);
}

bool Audio::PreloadMusic(const wchar_t* fileName)
{
    if (!engine)
        return false;
    auto& track = tracks[fileName];
    if (track.voice)
        return true;
    if (!ReadWave(fileName, MusicChannels, track.samples))
        return false;
    const auto format = MakeFormat(MusicChannels);
    IXAudio2SourceVoice* next = nullptr;
    if (FAILED(engine->CreateSourceVoice(&next, &format)))
        return false;
    XAUDIO2_BUFFER buffer{};
    buffer.AudioBytes = static_cast<UINT32>(track.samples.size());
    buffer.pAudioData = track.samples.data();
    buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
    if (FAILED(next->SubmitSourceBuffer(&buffer)))
    {
        next->DestroyVoice();
        return false;
    }
    track.voice = next;
    return true;
}

bool Audio::LoadMusic(const wchar_t* fileName)
{
    if (!PreloadMusic(fileName))
        return false;
    auto* next = tracks.at(fileName).voice;
    if (next == musicVoice)
        return true;
    if (FAILED(next->SetVolume(musicVolume)) || FAILED(next->Start()))
        return false;
    if (musicVoice)
        musicVoice->Stop();
    musicVoice = next;
    return true;
}

void Audio::SetLevels(float music, float effects)
{
    musicGain = music;
    effectGain = effects;
    SetMusicVolume(requestedVolume);
}

void Audio::SetMusicVolume(float volume)
{
    requestedVolume = volume;
    musicVolume = volume * musicGain;
    if (musicVoice)
    {
        musicVoice->SetVolume(musicVolume);
    }
}

void Audio::Play(SoundId sound, float volume, float pitch, float pitchJitter)
{
    if (!engine || sound < 0 || sound >= static_cast<SoundId>(sounds.size()))
    {
        return;
    }

    // 지금 아무것도 틀고 있지 않은 재생기를 찾는다. 다 바쁘면 이번 소리는 건너뛴다.
    IXAudio2SourceVoice* freeVoice = nullptr;
    for (IXAudio2SourceVoice* voice : voices)
    {
        if (!voice)
        {
            continue;
        }
        XAUDIO2_VOICE_STATE state{};
        voice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if (state.BuffersQueued == 0)
        {
            freeVoice = voice;
            break;
        }
    }
    if (!freeVoice)
    {
        return;
    }

    if (pitchJitter > 0.0f)
    {
        pitch *= std::uniform_real_distribution<float>(1.0f - pitchJitter, 1.0f + pitchJitter)(random);
    }

    const std::vector<BYTE>& samples = sounds[sound];
    XAUDIO2_BUFFER buffer{};
    buffer.AudioBytes = static_cast<UINT32>(samples.size());
    buffer.pAudioData = samples.data();
    buffer.Flags = XAUDIO2_END_OF_STREAM;

    freeVoice->SetVolume(volume * effectGain);
    freeVoice->SetFrequencyRatio(pitch);
    freeVoice->SubmitSourceBuffer(&buffer);
}
