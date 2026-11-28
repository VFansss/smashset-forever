#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>

#include "core/audio_events.hpp"

namespace smashset::platform {

class ISoundPlayer {
public:
    virtual ~ISoundPlayer() = default;

    virtual bool load(SfxId id, const std::filesystem::path& path) = 0;
    virtual bool load_from_memory(SfxId id, std::span<const std::uint8_t> wav_bytes) = 0;
    virtual bool play(SfxId id) = 0;
    virtual void stop_all() = 0;

    [[nodiscard]] virtual bool is_available() const noexcept = 0;
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
};

[[nodiscard]] std::unique_ptr<ISoundPlayer> create_null_sound_player();
[[nodiscard]] std::unique_ptr<ISoundPlayer> create_sdl_sound_player();

}  // namespace smashset::platform
