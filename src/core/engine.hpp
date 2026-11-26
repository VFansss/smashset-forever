#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

#include "core/asset_locator.hpp"
#include "core/audio_events.hpp"
#include "core/framebuffer.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "core/localization.hpp"
#include "core/ranking.hpp"
#include "core/text_renderer.hpp"
#include "core/types.hpp"
#include "game/menu_assets.hpp"
#include "game/scenes.hpp"

namespace smashset {

// Display, timing, and color-key constants verified from SmashSet.exe (0x0044185f, 0x00450437).
inline constexpr std::int32_t kDefaultScreenWidth = 640;
inline constexpr std::int32_t kDefaultScreenHeight = 480;
inline constexpr std::uint32_t kFixedTickHz = 60;
inline constexpr Color32 kDefaultColorKey{0, 0, 0, 255};

class Engine {
public:
    Engine();

    void init(std::optional<std::filesystem::path> data_root,
              std::uint32_t rng_seed = 0x534D5348U,
              Localization::ShiftJisDecoder sjis_decoder = {});

    void init_synthetic(MenuAssets assets,
                        GameData game_data = default_game_data(),
                        RankingData ranking = default_ranking_data(),
                        KeyConfig key_config = default_key_config(),
                        std::uint32_t rng_seed = 0x534D5348U,
                        Localization localization = Localization{});

    void set_text_renderer(ITextRenderer* renderer) noexcept { text_renderer_ = renderer; }
    void set_language(Language lang) {
        localization_.set_language(lang);
        session_.refresh_description(ranking_, localization_);
    }

    void tick(const InputState& input);
    void render();

    [[nodiscard]] const Framebuffer& framebuffer() const noexcept { return framebuffer_; }
    [[nodiscard]] std::uint64_t tick_count() const noexcept { return tick_count_; }
    [[nodiscard]] bool assets_loaded() const noexcept { return assets_loaded_; }
    [[nodiscard]] bool quit_requested() const noexcept { return session_.quit_requested(); }

    [[nodiscard]] SceneId current_scene() const noexcept { return session_.current_scene(); }
    [[nodiscard]] std::size_t current_cursor() const noexcept { return session_.current_cursor(); }
    [[nodiscard]] bool is_menu_open() const noexcept { return session_.is_menu_open(); }
    [[nodiscard]] MenuAction last_action() const noexcept { return session_.last_action(); }
    [[nodiscard]] Language language() const noexcept { return localization_.language(); }

    [[nodiscard]] const GameData& game_data() const noexcept { return game_data_; }
    [[nodiscard]] const RankingData& ranking_data() const noexcept { return ranking_; }
    [[nodiscard]] const KeyConfig& key_config() const noexcept { return key_config_; }
    [[nodiscard]] const Localization& localization() const noexcept { return localization_; }
    [[nodiscard]] const BgScroller& bg_scroller() const noexcept { return session_.bg_scroller(); }
    [[nodiscard]] const MessageLog& message_log() const noexcept {
        return session_.message_log();
    }

    [[nodiscard]] std::vector<AudioCommand> take_audio_commands();

    [[nodiscard]] std::optional<std::filesystem::path> resolve_asset(
        std::string_view relative_path) const;

private:
    void render_diagnostic_fallback() noexcept;

    Framebuffer framebuffer_;
    std::optional<AssetLocator> locator_;
    MenuAssets assets_;
    GameData game_data_;
    RankingData ranking_;
    KeyConfig key_config_;
    Localization localization_;
    ITextRenderer* text_renderer_ = nullptr;
    KeyStateTracker key_tracker_;
    MenuSession session_;
    std::vector<AudioCommand> pending_audio_;
    std::uint64_t tick_count_ = 0;
    bool assets_loaded_ = false;
};

}  // namespace smashset
