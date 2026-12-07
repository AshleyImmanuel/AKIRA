#pragma once

#include <string_view>
#include <cstdint>
#include <vector>

namespace akira::audio {

enum class SoundEffect {
    Jump,
    Collect,
    HazardHit,
    LevelWin
};

class AudioEngine {
public:
    static bool Initialize();
    static void Shutdown();

    static void PlayEffect(SoundEffect effect);
    static void SetMasterVolume(float volume);
    [[nodiscard]] static float GetMasterVolume();

    // Generates uncompressed 16-bit 44.1kHz mono PCM waveform in memory
    static std::vector<uint8_t> SynthesizeWav(SoundEffect effect);

private:
    static inline float s_masterVolume{0.8f};
    static inline bool s_initialized{false};
};

} // namespace akira::audio
