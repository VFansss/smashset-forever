#include "platform/audio/music_player.hpp"

namespace smashset::platform {

namespace {

class NullMusicPlayer final : public IMusicPlayer {
public:
    bool play(const std::filesystem::path& path, bool loop) override {
        (void)path;
        (void)loop;
        playing_ = false;
        return false;
    }

    void stop() override { playing_ = false; }
    void pause() override {}
    void resume() override {}
    void update() override {}

    [[nodiscard]] bool is_playing() const noexcept override { return playing_; }
    [[nodiscard]] std::string_view name() const noexcept override { return "NullMusicPlayer"; }

private:
    bool playing_ = false;
};

}  // namespace

std::unique_ptr<IMusicPlayer> create_null_music_player() {
    return std::make_unique<NullMusicPlayer>();
}

#ifndef _WIN32
std::unique_ptr<IMusicPlayer> create_platform_music_player() {
    return create_sdl_midi_music_player();
}
#endif

}  // namespace smashset::platform
