#include "akira/audio/AudioEngine.hpp"
#include "akira/core/Log.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#ifdef PlaySound
#undef PlaySound
#endif
#endif

namespace akira::audio {

#pragma pack(push, 1)
struct WavHeader {
    char riffTag[4] = {'R', 'I', 'F', 'F'};
    uint32_t riffLength = 0;
    char waveTag[4] = {'W', 'A', 'V', 'E'};
    char fmtTag[4] = {'f', 'm', 't', ' '};
    uint32_t fmtLength = 16;
    uint16_t audioFormat = 1; // PCM
    uint16_t numChannels = 1; // Mono
    uint32_t sampleRate = 44100;
    uint32_t byteRate = 44100 * 2;
    uint16_t blockAlign = 2;
    uint16_t bitsPerSample = 16;
    char dataTag[4] = {'d', 'a', 't', 'a'};
    uint32_t dataLength = 0;
};
#pragma pack(pop)

static std::vector<uint8_t> s_jumpWav;
static std::vector<uint8_t> s_collectWav;
static std::vector<uint8_t> s_hitWav;
static std::vector<uint8_t> s_winWav;

bool AudioEngine::Initialize() {
    if (s_initialized) return true;

    s_jumpWav = SynthesizeWav(SoundEffect::Jump);
    s_collectWav = SynthesizeWav(SoundEffect::Collect);
    s_hitWav = SynthesizeWav(SoundEffect::HazardHit);
    s_winWav = SynthesizeWav(SoundEffect::LevelWin);

    s_initialized = true;
    core::Logger::Info("AudioEngine initialized with procedural PCM sound synthesizer");
    return true;
}

void AudioEngine::Shutdown() {
#if defined(_WIN32)
    PlaySoundA(nullptr, nullptr, 0);
#endif
    s_jumpWav.clear();
    s_collectWav.clear();
    s_hitWav.clear();
    s_winWav.clear();
    s_initialized = false;
    core::Logger::Info("AudioEngine shut down cleanly");
}

void AudioEngine::SetMasterVolume(float volume) {
    s_masterVolume = std::clamp(volume, 0.0f, 1.0f);
}

float AudioEngine::GetMasterVolume() {
    return s_masterVolume;
}

void AudioEngine::PlayEffect(SoundEffect effect) {
    if (!s_initialized || s_masterVolume <= 0.001f) return;

    const std::vector<uint8_t>* wav = nullptr;
    switch (effect) {
        case SoundEffect::Jump:      wav = &s_jumpWav; break;
        case SoundEffect::Collect:   wav = &s_collectWav; break;
        case SoundEffect::HazardHit: wav = &s_hitWav; break;
        case SoundEffect::LevelWin:  wav = &s_winWav; break;
    }

#if defined(_WIN32)
    if (wav && !wav->empty()) {
        ::PlaySoundA(reinterpret_cast<LPCSTR>(wav->data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
#endif
}

std::vector<uint8_t> AudioEngine::SynthesizeWav(SoundEffect effect) {
    constexpr uint32_t sampleRate = 44100;
    float duration = 0.2f;

    if (effect == SoundEffect::Jump) duration = 0.18f;
    else if (effect == SoundEffect::Collect) duration = 0.16f;
    else if (effect == SoundEffect::HazardHit) duration = 0.22f;
    else if (effect == SoundEffect::LevelWin) duration = 0.45f;

    uint32_t numSamples = static_cast<uint32_t>(sampleRate * duration);
    std::vector<int16_t> samples(numSamples, 0);

    for (uint32_t i = 0; i < numSamples; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(sampleRate);
        float progress = t / duration;
        float sample = 0.0f;

        if (effect == SoundEffect::Jump) {
            // Rising pitch sweep: 240Hz -> 680Hz
            float freq = 240.0f + 440.0f * progress;
            float envelope = 1.0f - progress;
            sample = std::sin(2.0f * 3.14159265f * freq * t) * envelope;
        } else if (effect == SoundEffect::Collect) {
            // Two-tone bright chime: 880Hz then 1320Hz
            float freq = (progress < 0.5f) ? 880.0f : 1320.0f;
            float localT = (progress < 0.5f) ? t : (t - duration * 0.5f);
            float envelope = 1.0f - (progress < 0.5f ? (progress * 2.0f) : ((progress - 0.5f) * 2.0f));
            sample = std::sin(2.0f * 3.14159265f * freq * localT) * envelope;
        } else if (effect == SoundEffect::HazardHit) {
            // Low pitch downward crunch: 180Hz -> 40Hz with noise
            float freq = 180.0f * (1.0f - progress * 0.8f);
            float noise = (static_cast<float>(rand() % 1000) / 500.0f) - 1.0f;
            float envelope = (1.0f - progress) * (1.0f - progress);
            sample = (std::sin(2.0f * 3.14159265f * freq * t) * 0.6f + noise * 0.4f) * envelope;
        } else if (effect == SoundEffect::LevelWin) {
            // Triumphant arpeggio: C5 -> E5 -> G5 -> C6
            float subProg = progress * 4.0f;
            int note = static_cast<int>(subProg);
            float noteT = t - (note * (duration / 4.0f));
            float freq = 523.25f;
            if (note == 1) freq = 659.25f;
            else if (note == 2) freq = 783.99f;
            else if (note >= 3) freq = 1046.50f;
            sample = std::sin(2.0f * 3.14159265f * freq * noteT);
        }

        samples[i] = static_cast<int16_t>(sample * 30000.0f);
    }

    uint32_t dataBytes = numSamples * sizeof(int16_t);
    WavHeader header;
    header.dataLength = dataBytes;
    header.riffLength = sizeof(WavHeader) - 8 + dataBytes;

    std::vector<uint8_t> wavData(sizeof(WavHeader) + dataBytes);
    std::memcpy(wavData.data(), &header, sizeof(WavHeader));
    std::memcpy(wavData.data() + sizeof(WavHeader), samples.data(), dataBytes);

    return wavData;
}

} // namespace akira::audio
