#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/asset_locator.hpp"
#include "core/asset_source.hpp"
#include "core/audio_events.hpp"
#include "core/forever_config.hpp"
#include "core/framebuffer.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "core/key_item_set.hpp"
#include "core/palette_config.hpp"
#include "core/ranking.hpp"
#include "core/save_transfer.hpp"
#include "core/stage_patterns.hpp"
#include "core/text_renderer.hpp"
#include "core/types.hpp"
#include "game/menu_assets.hpp"
#include "game/scenes.hpp"
#include "game/trial/gameplay_assets.hpp"
#include "translations/localization.hpp"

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

    void init_with_source(std::unique_ptr<IAssetSource> asset_source,
                          std::optional<std::filesystem::path> writable_save_root = std::nullopt,
                          std::uint32_t rng_seed = 0x534D5348U,
                          Localization::ShiftJisDecoder sjis_decoder = {});

    void init_synthetic(MenuAssets assets,
                        GameData game_data = default_game_data(),
                        RankingData ranking = default_ranking_data(),
                        KeyConfig key_config = default_key_config(),
                        std::uint32_t rng_seed = 0x534D5348U,
                        Localization localization = Localization{},
                        KeyItemSet key_item_set = default_key_item_set(),
                        std::optional<std::filesystem::path> writable_save_root = std::nullopt);

    void set_text_renderer(ITextRenderer* renderer) noexcept { text_renderer_ = renderer; }

    /// Platform-provided help text shown instead of the diagnostic pattern when game data is missing
    /// (first line is the title). Empty keeps the plain diagnostic pattern.
    void set_missing_assets_message(std::vector<std::string> lines) {
        missing_assets_message_ = std::move(lines);
    }
    void set_gameplay_assets(GameplayAssets assets) { gameplay_assets_ = std::move(assets); }
    void set_stage_config(std::vector<StageStyle> styles, StagePatterns patterns) {
        stage_styles_ = std::move(styles);
        stage_patterns_ = std::move(patterns);
    }
    void set_language(Language lang) {
        localization_.set_language(lang);
        forever_config_.set_language_from_code(localization_.language_code());
        session_.refresh_description(ranking_, key_item_set_, localization_);
    }
    bool set_language_by_code(std::string_view code) {
        if (!localization_.set_language_by_code(code)) {
            return false;
        }
        forever_config_.set_language_from_code(localization_.language_code());
        session_.refresh_description(ranking_, key_item_set_, localization_);
        return true;
    }

    /// One-way debug unlock activation: unlocks all modes/key items in RAM and disables disk saves.
    void enable_debug_mode(bool play_sfx = true);

    /// One-way infinite Key Item cheat: prevents active hotbar and shield charge consumption.
    void enable_infinite_items_mode(bool play_sfx = true);

    void tick(const InputState& input);
    void render();
    void set_save_data_available(bool available) noexcept {
        session_.set_save_data_available(available);
    }
    bool take_save_data_request() noexcept { return session_.take_save_data_request(); }
    [[nodiscard]] Result<bool> restore_memory_card(const SaveTransferManager::Payload& payload);
    [[nodiscard]] Result<bool> reset_savegame();
    [[nodiscard]] SaveTransferSnapshot memory_card() const {
        return {game_data_, key_item_set_, ranking_};
    }
    void draw_savedata_panel(std::span<const std::string> lines);

    /// Flushes GameData.sav, Ranking.sav, and KeyConf.sav once on clean exit (suppressed in debug mode).
    void shutdown();

    /// Flushes all persistent save files (GameData, Ranking, KeyConf, KeyItemSet, Forever.dat).
    void flush_persistent_saves();

    [[nodiscard]] const Framebuffer& framebuffer() const noexcept { return framebuffer_; }
    [[nodiscard]] std::uint64_t tick_count() const noexcept { return tick_count_; }
    [[nodiscard]] bool assets_loaded() const noexcept { return assets_loaded_; }
    [[nodiscard]] bool quit_requested() const noexcept { return session_.quit_requested(); }
    /// True when the game itself should switch the window to fullscreen. Always false on platforms where
    /// the host owns fullscreen (see set_fullscreen_option_available); the saved preference is kept as-is.
    [[nodiscard]] bool fullscreen_enabled() const noexcept {
        return forever_config_.fullscreen && session_.fullscreen_option_available();
    }

    /// Called by the platform layer: false on Web/Android, where OPTION -> Full Screen is grayed out.
    void set_fullscreen_option_available(bool available) noexcept {
        session_.set_fullscreen_option_available(available);
    }

    /// Called by the platform layer: true on Android, where OPTION -> Full Screen is not shown at all.
    void set_fullscreen_option_hidden(bool hidden) noexcept {
        session_.set_fullscreen_option_hidden(hidden);
    }

    /// Called by the platform layer: false on Android, where two-player VS is not offered yet. Call it before
    /// init*() so the first title menu is built without VS (later calls apply from the next title visit).
    void set_vs_local_available(bool available) noexcept {
        session_.set_vs_local_available(available);
    }

    void set_vs_mode_available(bool available) noexcept {
        session_.set_vs_mode_available(available);
    }

    /// Called by the platform layer: false on Android, which has no keyboard to remap. Like
    /// set_vs_mode_available, call it before init*().
    void set_key_conf_available(bool available) noexcept {
        session_.set_key_conf_available(available);
    }

    /// Called by the platform layer: true on Web/Android so BACKSPACE also leaves OPTION / KEY CONF.
    void set_backspace_back_enabled(bool enabled) noexcept {
        session_.set_backspace_back_enabled(enabled);
    }
    [[nodiscard]] bool fps_overlay_enabled() const noexcept {
        return session_.fps_overlay_enabled();
    }
    [[nodiscard]] bool debug_spinner_enabled() const noexcept {
        return session_.debug_spinner_enabled();
    }
    [[nodiscard]] std::size_t pad_hotbar_slot() const noexcept { return pad_hotbar_slot_; }
    [[nodiscard]] bool pad_hotbar_cursor_visible() const noexcept {
        return pad_hotbar_cursor_visible_;
    }

    [[nodiscard]] SceneId current_scene() const noexcept { return session_.current_scene(); }
    [[nodiscard]] std::size_t current_cursor() const noexcept { return session_.current_cursor(); }
    [[nodiscard]] std::size_t option_cursor() const noexcept { return session_.option_cursor(); }
    [[nodiscard]] std::size_t key_item_cursor() const noexcept {
        return session_.key_item_cursor();
    }
    [[nodiscard]] std::size_t key_conf_step() const noexcept { return session_.key_conf_step(); }
    [[nodiscard]] VsRule vs_rule() const noexcept { return session_.vs_rule(); }
    [[nodiscard]] std::int32_t vs_p1_wins() const noexcept { return session_.vs_p1_wins(); }
    [[nodiscard]] std::int32_t vs_p2_wins() const noexcept { return session_.vs_p2_wins(); }
    [[nodiscard]] bool is_menu_open() const noexcept { return session_.is_menu_open(); }
    [[nodiscard]] bool debug_mode() const noexcept { return session_.debug_mode(); }
    [[nodiscard]] bool infinite_items_mode() const noexcept {
        return session_.infinite_items_mode();
    }
    [[nodiscard]] MenuAction last_action() const noexcept { return session_.last_action(); }
    [[nodiscard]] Language language() const noexcept { return localization_.language(); }

    [[nodiscard]] const GameData& game_data() const noexcept { return game_data_; }
    [[nodiscard]] const RankingData& ranking_data() const noexcept { return ranking_; }
    [[nodiscard]] const KeyConfig& key_config() const noexcept { return key_config_; }
    [[nodiscard]] const KeyItemSet& key_item_set() const noexcept { return key_item_set_; }
    [[nodiscard]] const ForeverConfig& forever_config() const noexcept { return forever_config_; }
    [[nodiscard]] const Localization& localization() const noexcept { return localization_; }
    [[nodiscard]] const GameplayAssets& gameplay_assets() const noexcept {
        return gameplay_assets_;
    }
    [[nodiscard]] const StagePatterns& stage_patterns() const noexcept { return stage_patterns_; }
    [[nodiscard]] const std::vector<StageStyle>& stage_styles() const noexcept {
        return stage_styles_;
    }
    [[nodiscard]] const TrialSession& trial_session() const noexcept {
        return session_.trial_session();
    }
    [[nodiscard]] TrialSession& mutable_trial_session() noexcept {
        return session_.mutable_trial_session();
    }
    [[nodiscard]] const VsSession& vs_session() const noexcept { return session_.vs_session(); }
    [[nodiscard]] VsSession& mutable_vs_session() noexcept {
        return session_.mutable_vs_session();
    }
    [[nodiscard]] const BgScroller& bg_scroller() const noexcept { return session_.bg_scroller(); }
    [[nodiscard]] const MessageLog& message_log() const noexcept {
        return session_.message_log();
    }

    /// Icon of the Key Item equipped in hotbar slot `slot` (0-7), as the TRIAL hotbar shows it (the
    /// used-up variant once a TRIAL run has no charges left), or nullptr for an empty slot. Used by
    /// hosts that draw their own slot previews (Android touch controls).
    [[nodiscard]] const BmpImage* key_item_slot_icon(std::size_t slot) const noexcept;

    [[nodiscard]] std::vector<AudioCommand> take_audio_commands();

    [[nodiscard]] std::optional<std::filesystem::path> resolve_asset(
        std::string_view relative_path) const;
    [[nodiscard]] Result<std::vector<std::uint8_t>> read_asset_bytes(
        std::string_view relative_path) const;
    [[nodiscard]] const IAssetSource* asset_source() const noexcept { return asset_source_.get(); }
    [[nodiscard]] std::string asset_source_description() const;

private:
    void reset_runtime_state();
    void init_from_configured_sources(std::uint32_t rng_seed,
                                      Localization::ShiftJisDecoder sjis_decoder);
    void apply_gamepad_inputs(const InputState& input,
                              std::array<bool, kKeyboardKeyCount>& raw_keys);
    void flush_save_requests(const SessionSaveRequests& requests);
    void render_diagnostic_fallback() noexcept;

    Framebuffer framebuffer_;
    std::unique_ptr<IAssetSource> asset_source_;
    std::optional<AssetLocator> save_locator_;
    MenuAssets assets_;
    GameplayAssets gameplay_assets_;
    std::vector<StageStyle> stage_styles_;
    StagePatterns stage_patterns_;
    GameData game_data_;
    RankingData ranking_;
    KeyConfig key_config_;
    KeyItemSet key_item_set_;
    ForeverConfig forever_config_;
    Localization localization_;
    ITextRenderer* text_renderer_ = nullptr;
    std::vector<std::string> missing_assets_message_;
    KeyStateTracker key_tracker_;
    MenuSession session_;
    std::vector<AudioCommand> pending_audio_;
    std::array<PlayerPadInput, 2> prev_pads_{};
    std::size_t pad_hotbar_slot_ = 0;
    bool pad_hotbar_cursor_visible_ = false;
    std::uint64_t tick_count_ = 0;
    bool assets_loaded_ = false;
    bool prev_mouse_left_ = false;
    bool prev_mouse_right_ = false;
    bool shutdown_flushed_ = false;
    bool save_recovery_blocked_ = false;
};

}  // namespace smashset
