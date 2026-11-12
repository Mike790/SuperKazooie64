// This file should eventually go to LUS as the AI api.
//
// The audio interface, backed by the libultraship audio player. The decomp's
// audio manager runs its original path and this is the DAC at the end of it.

#include "OS.h"

#include <libultraship/libultraship.h>

#include "port/UI/cvar_prefixes.h"

extern "C" {
#include "port/Patches/Patches.h"
#include "libultraship/libultra/types.h"
#include "libultraship/libultra/os.h"
int32_t AudioPlayerBuffered(void);
int32_t AudioPlayerGetDesiredBuffered(void);
void AudioPlayerPlayFrame(const uint8_t* buf, size_t len);
}

#include <cstring>
#include <vector>
#ifdef SK64_TRANSPLANT
#include <algorithm>
#include <array>
#include <fstream>
#include <mutex>
#include <unordered_map>
#endif

extern "C" u32 osAiGetLength(void) {
    int32_t excess = AudioPlayerBuffered() - AudioPlayerGetDesiredBuffered();
    return excess > 0 ? (u32)excess * 4 : 0;
}

// Audio pacing
namespace {

#ifdef SK64_TRANSPLANT
using MarioSoundBank = std::unordered_map<uint32_t, std::vector<int16_t>>;

MarioSoundBank LoadMarioSounds() {
    std::ifstream file(Ship::Context::LocateFileAcrossAppDirs("mario-sounds.bin"), std::ios::binary);
    char magic[8];
    uint32_t count = 0;
    if (!file.read(magic, sizeof(magic)) || std::memcmp(magic, "SK64SN01", sizeof(magic)) ||
        !file.read(reinterpret_cast<char*>(&count), sizeof(count)) || count > 2560) {
        SPDLOG_WARN("SK64: could not load mario-sounds.bin");
        return {};
    }
    MarioSoundBank sounds;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t key, samples;
        if (!file.read(reinterpret_cast<char*>(&key), sizeof(key)) ||
            !file.read(reinterpret_cast<char*>(&samples), sizeof(samples)) ||
            key >= 2560 || samples == 0 || samples > 22000 * 30) {
            SPDLOG_WARN("SK64: invalid Mario sound header");
            return {};
        }
        auto& clip = sounds[key];
        clip.resize(samples);
        if (!file.read(reinterpret_cast<char*>(clip.data()), clip.size() * sizeof(int16_t))) {
            SPDLOG_WARN("SK64: truncated Mario sound data");
            return {};
        }
    }
    SPDLOG_INFO("SK64: loaded {} Mario sound cues", sounds.size());
    return sounds;
}

struct MarioVoice {
    const std::vector<int16_t>* clip = nullptr;
    size_t cursor = 0;
    uint8_t priority = 0;
};

std::mutex sMarioAudioMutex;
std::array<MarioVoice, 10> sMarioVoices;

bool MixMarioSounds(const int16_t* source, size_t samples, float masterVolume, std::vector<int16_t>& mixed) {
    std::lock_guard lock(sMarioAudioMutex);
    if (std::none_of(sMarioVoices.begin(), sMarioVoices.end(), [](const auto& voice) { return voice.clip; })) {
        return false;
    }
    const float volume = port_getSfxVolume() * 0.55f;
    mixed.resize(samples);
    for (size_t i = 0; i + 1 < samples; i += 2) {
        int mario = 0;
        for (auto& voice : sMarioVoices) {
            if (!voice.clip) continue;
            mario += (*voice.clip)[voice.cursor++];
            if (voice.cursor == voice.clip->size()) voice = {};
        }
        for (size_t channel = i; channel < i + 2; ++channel) {
            float value = (source[channel] + mario * volume) * masterVolume;
            mixed[channel] = static_cast<int16_t>(std::clamp(value, -32768.0f, 32767.0f));
        }
    }
    return true;
}
#endif

int32_t sCatchupOwed = 0;
bool sLastFrameWasCatchup = false;

int32_t AudioCatchupFrames() {
    constexpr int32_t kFrameSamples = 736;
    if (sLastFrameWasCatchup) {
        return 0;
    }
    if (port_audioHeld() || port_audioStallHold()) {
        return 0;
    }
    const int32_t deficit = AudioPlayerGetDesiredBuffered() - AudioPlayerBuffered();
    return deficit >= kFrameSamples ? 1 : 0;
}

} // namespace

#ifdef SK64_TRANSPLANT
extern "C" bool sk64Audio_play(uint32_t soundBits) {
    static const auto sounds = LoadMarioSounds();
    const uint32_t bank = soundBits >> 28;
    const uint32_t id = (soundBits >> 16) & 0xff;
    const auto clip = sounds.find((bank << 8) | id);
    if (clip == sounds.end()) return false;
    const uint8_t priority = (soundBits >> 8) & 0xff;
    std::lock_guard lock(sMarioAudioMutex);
    auto& voice = sMarioVoices[bank];
    if (!voice.clip || priority >= voice.priority) voice = { &clip->second, 0, priority };
    return true;
}

extern "C" void sk64Audio_stopAll(void) {
    std::lock_guard lock(sMarioAudioMutex);
    sMarioVoices.fill({});
}
#endif

extern "C" int32_t port_audioPumpShouldWait(void) {
    if (sCatchupOwed > 0) {
        sCatchupOwed--;
        sLastFrameWasCatchup = true;
        return 0;
    }
    sLastFrameWasCatchup = false;
    return 1;
}

extern "C" s32 osAiSetNextBuffer(void* buff, size_t len) {
    static bool sPrimed = false;
    if (!sPrimed) {
        sPrimed = true;
        std::vector<uint8_t> silence((size_t)AudioPlayerGetDesiredBuffered() * 4, 0);
        AudioPlayerPlayFrame(silence.data(), silence.size());
    }

    float masterVol = CVarGetInteger(CVAR_SETTING("Volume.Master"), 40) / 100.0f;
    static thread_local std::vector<int16_t> scaled;
    const int16_t* src = (const int16_t*)buff;
#ifdef SK64_TRANSPLANT
    if (MixMarioSounds(src, len / sizeof(int16_t), std::min(masterVol, 1.0f), scaled)) {
        AudioPlayerPlayFrame(reinterpret_cast<const uint8_t*>(scaled.data()), len);
        sCatchupOwed = AudioCatchupFrames();
        return 0;
    }
#endif
    if (masterVol >= 1.0f) {
        AudioPlayerPlayFrame((const uint8_t*)buff, len);
        sCatchupOwed = AudioCatchupFrames();
        return 0;
    }
    scaled.resize(len / 2);
    for (size_t i = 0; i < scaled.size(); i++) {
        scaled[i] = (int16_t)(src[i] * masterVol);
    }
    AudioPlayerPlayFrame((const uint8_t*)scaled.data(), len);
    sCatchupOwed = AudioCatchupFrames();
    return 0;
}
