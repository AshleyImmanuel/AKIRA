#include "akira/audio/AudioEngine.hpp"
#include "akira/core/Log.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace akira;

static void Expect(bool condition, const char* msg) {
    if (!condition) {
        core::Logger::Error("Audio Test Assertion Failed: {}", msg);
        std::exit(1);
    }
}

template <typename T>
static T ReadLe(const std::vector<uint8_t>& buf, size_t offset) {
    T val{};
    std::memcpy(&val, buf.data() + offset, sizeof(T));
    return val;
}

static void VerifyWavSynthesis(audio::SoundEffect effect) {
    auto wav = audio::AudioEngine::SynthesizeWav(effect);
    Expect(wav.size() > 44, "Synthesized WAV must be larger than the 44-byte header");

    // RIFF / WAVE / fmt  / data chunk markers
    Expect(std::memcmp(wav.data(), "RIFF", 4) == 0, "WAV header must start with RIFF");
    Expect(std::memcmp(wav.data() + 8, "WAVE", 4) == 0, "WAV header must contain WAVE format tag");
    Expect(std::memcmp(wav.data() + 12, "fmt ", 4) == 0, "WAV header must contain fmt  chunk");
    Expect(std::memcmp(wav.data() + 36, "data", 4) == 0, "WAV header must contain data chunk");

    // Verify PCM format metadata (16-bit 44.1kHz mono PCM)
    const uint32_t riffLength = ReadLe<uint32_t>(wav, 4);
    const uint32_t fmtLength = ReadLe<uint32_t>(wav, 16);
    const uint16_t audioFormat = ReadLe<uint16_t>(wav, 20);
    const uint16_t numChannels = ReadLe<uint16_t>(wav, 22);
    const uint32_t sampleRate = ReadLe<uint32_t>(wav, 24);
    const uint16_t bitsPerSample = ReadLe<uint16_t>(wav, 34);
    const uint32_t dataLength = ReadLe<uint32_t>(wav, 40);

    Expect(riffLength == wav.size() - 8, "WAV riffLength must match total size minus 8");
    Expect(fmtLength == 16, "PCM fmt chunk size must be 16");
    Expect(audioFormat == 1, "WAV audioFormat must be 1 (PCM)");
    Expect(numChannels == 1, "WAV must be mono (1 channel)");
    Expect(sampleRate == 44100, "WAV sampleRate must be 44100 Hz");
    Expect(bitsPerSample == 16, "WAV bitsPerSample must be 16");

    const size_t payloadBytes = wav.size() - 44;
    Expect(dataLength == payloadBytes, "WAV dataLength must match payload byte count");
    Expect(payloadBytes > 0 && (payloadBytes % sizeof(int16_t)) == 0,
           "PCM payload must be a non-empty multiple of 16-bit samples");

    bool hasNonZeroSample = false;
    for (size_t offset = 44; offset < wav.size(); offset += sizeof(int16_t)) {
        const int16_t sample = ReadLe<int16_t>(wav, offset);
        if (sample != 0) {
            hasNonZeroSample = true;
            break;
        }
    }
    Expect(hasNonZeroSample, "Synthesized PCM payload must contain non-zero audio samples");
}

int main() {
    core::Logger::Info("Running AkiraAudio Unit Tests...");

    const std::array<audio::SoundEffect, 4> effects = {
        audio::SoundEffect::Jump,
        audio::SoundEffect::Collect,
        audio::SoundEffect::HazardHit,
        audio::SoundEffect::LevelWin
    };
    for (const auto effect : effects) {
        VerifyWavSynthesis(effect);
    }

    audio::AudioEngine::SetMasterVolume(-0.5f);
    Expect(std::abs(audio::AudioEngine::GetMasterVolume() - 0.0f) < 1e-5f,
           "SetMasterVolume(-0.5f) must clamp to 0.0f");

    audio::AudioEngine::SetMasterVolume(2.0f);
    Expect(std::abs(audio::AudioEngine::GetMasterVolume() - 1.0f) < 1e-5f,
           "SetMasterVolume(2.0f) must clamp to 1.0f");

    audio::AudioEngine::SetMasterVolume(0.6f);
    Expect(std::abs(audio::AudioEngine::GetMasterVolume() - 0.6f) < 1e-5f,
           "SetMasterVolume(0.6f) must preserve 0.6f");

    core::Logger::Info("All AkiraAudio unit tests PASSED.");
    return 0;
}
