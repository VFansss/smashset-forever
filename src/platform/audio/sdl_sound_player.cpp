#include "platform/audio/sound_player.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <string>

namespace smashset::platform {

namespace {

[[nodiscard]] std::string path_to_utf8(const std::filesystem::path& path) {
    const std::u8string u8 = path.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

struct SoundSlot {
    SDL_AudioStream* stream = nullptr;
    Uint8* buffer = nullptr;
    Uint32 length = 0;
};

class SdlSoundPlayer final : public ISoundPlayer {
public:
    SdlSoundPlayer() {
        device_ = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    }

    ~SdlSoundPlayer() override {
        for (auto& slot : slots_) {
            if (slot.stream != nullptr) {
                SDL_DestroyAudioStream(slot.stream);
                slot.stream = nullptr;
            }
            if (slot.buffer != nullptr) {
                SDL_free(slot.buffer);
                slot.buffer = nullptr;
            }
            slot.length = 0;
        }
        if (device_ != 0) {
            SDL_CloseAudioDevice(device_);
            device_ = 0;
        }
    }

    bool load(SfxId id, const std::filesystem::path& path) override {
        if (device_ == 0 || slot_index(id) >= slots_.size()) {
            return false;
        }
        SDL_AudioSpec wav_spec{};
        Uint8* wav_buf = nullptr;
        Uint32 wav_len = 0;
        const std::string utf8_path = path_to_utf8(path);
        if (!SDL_LoadWAV(utf8_path.c_str(), &wav_spec, &wav_buf, &wav_len)) {
            return false;
        }
        return bind_wav_to_slot(id, wav_spec, wav_buf, wav_len);
    }

    bool load_from_memory(SfxId id, std::span<const std::uint8_t> wav_bytes) override {
        if (device_ == 0 || slot_index(id) >= slots_.size() || wav_bytes.empty()) {
            return false;
        }
        SDL_IOStream* io = SDL_IOFromConstMem(wav_bytes.data(), wav_bytes.size());
        if (io == nullptr) {
            return false;
        }
        SDL_AudioSpec wav_spec{};
        Uint8* wav_buf = nullptr;
        Uint32 wav_len = 0;
        if (!SDL_LoadWAV_IO(io, true, &wav_spec, &wav_buf, &wav_len)) {
            return false;
        }
        return bind_wav_to_slot(id, wav_spec, wav_buf, wav_len);
    }

    bool play(SfxId id) override {
        if (device_ == 0) {
            return false;
        }
        const auto idx = slot_index(id);
        if (idx >= slots_.size()) {
            return false;
        }

        SoundSlot& slot = slots_[idx];
        if (slot.stream == nullptr || slot.buffer == nullptr || slot.length == 0) {
            return false;
        }

        // Restart cleanly from the beginning on retrigger, matching DirectSound behavior (0x0044f6ed).
        SDL_ClearAudioStream(slot.stream);
        if (!SDL_PutAudioStreamData(slot.stream, slot.buffer, static_cast<int>(slot.length))) {
            return false;
        }
        SDL_FlushAudioStream(slot.stream);
        return true;
    }

    void stop_all() override {
        for (auto& slot : slots_) {
            if (slot.stream != nullptr) {
                SDL_ClearAudioStream(slot.stream);
            }
        }
    }

    [[nodiscard]] bool is_available() const noexcept override { return device_ != 0; }
    [[nodiscard]] std::string_view name() const noexcept override { return "SdlSoundPlayer"; }

private:
    bool bind_wav_to_slot(SfxId id,
                          const SDL_AudioSpec& wav_spec,
                          Uint8* wav_buf,
                          Uint32 wav_len) noexcept {
        const auto idx = slot_index(id);
        if (idx >= slots_.size() || device_ == 0) {
            SDL_free(wav_buf);
            return false;
        }

        unload_slot(slots_[idx]);
        SDL_AudioStream* stream = SDL_CreateAudioStream(&wav_spec, nullptr);
        if (stream == nullptr || !SDL_BindAudioStream(device_, stream)) {
            if (stream != nullptr) {
                SDL_DestroyAudioStream(stream);
            }
            SDL_free(wav_buf);
            return false;
        }

        slots_[idx].stream = stream;
        slots_[idx].buffer = wav_buf;
        slots_[idx].length = wav_len;
        return true;
    }

    [[nodiscard]] static constexpr std::size_t slot_index(SfxId id) noexcept {
        const auto raw = static_cast<std::size_t>(id);
        return (raw >= kSfxMinId && raw <= kSfxMaxId) ? (raw - kSfxMinId) : kSfxMaxId;
    }

    static void unload_slot(SoundSlot& slot) noexcept {
        if (slot.stream != nullptr) {
            SDL_DestroyAudioStream(slot.stream);
            slot.stream = nullptr;
        }
        if (slot.buffer != nullptr) {
            SDL_free(slot.buffer);
            slot.buffer = nullptr;
        }
        slot.length = 0;
    }

    SDL_AudioDeviceID device_ = 0;
    std::array<SoundSlot, kSfxMaxId> slots_{};
};

}  // namespace

std::unique_ptr<ISoundPlayer> create_sdl_sound_player() {
    auto player = std::make_unique<SdlSoundPlayer>();
    if (!player->is_available()) {
        return create_null_sound_player();
    }
    return player;
}

}  // namespace smashset::platform
