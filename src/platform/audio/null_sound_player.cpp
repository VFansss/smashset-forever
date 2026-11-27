#include "platform/audio/sound_player.hpp"

namespace smashset::platform {

namespace {

class NullSoundPlayer final : public ISoundPlayer {
public:
    bool load(SfxId id, const std::filesystem::path& path) override {
        (void)id;
        (void)path;
        return false;
    }

    bool load_from_memory(SfxId id, std::span<const std::uint8_t> wav_bytes) override {
        (void)id;
        (void)wav_bytes;
        return false;
    }

    bool play(SfxId id) override {
        (void)id;
        return false;
    }

    void stop_all() override {}

    [[nodiscard]] bool is_available() const noexcept override { return false; }
    [[nodiscard]] std::string_view name() const noexcept override { return "NullSoundPlayer"; }
};

}  // namespace

std::unique_ptr<ISoundPlayer> create_null_sound_player() {
    return std::make_unique<NullSoundPlayer>();
}

}  // namespace smashset::platform
