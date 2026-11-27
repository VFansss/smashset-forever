#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>

namespace smashset::platform {

class IMusicPlayer {
public:
    virtual ~IMusicPlayer() = default;

    virtual void preload(const std::filesystem::path& path) { (void)path; }
    virtual bool load_soundfont_from_memory(std::span<const std::uint8_t> sf2_bytes) {
        (void)sf2_bytes;
        return false;
    }
    virtual bool play_from_memory(std::span<const std::uint8_t> midi_bytes, bool loop) {
        (void)midi_bytes;
        (void)loop;
        return false;
    }
    virtual bool play(const std::filesystem::path& path, bool loop) = 0;
    virtual void stop() = 0;
    virtual void pause() = 0;
    virtual void resume() = 0;
    virtual void update() = 0;

    [[nodiscard]] virtual bool has_soundfont() const noexcept { return false; }
    [[nodiscard]] virtual bool is_playing() const noexcept = 0;
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
};

[[nodiscard]] std::unique_ptr<IMusicPlayer> create_null_music_player();
[[nodiscard]] std::unique_ptr<IMusicPlayer> create_sdl_midi_music_player();
[[nodiscard]] std::unique_ptr<IMusicPlayer> create_platform_music_player();

}  // namespace smashset::platform
