#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "core/audio_events.hpp"
#include "core/debug_cheat.hpp"
#include "core/forever_config.hpp"
#include "core/framebuffer.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "core/key_item_set.hpp"
#include "core/palette_config.hpp"
#include "core/ranking.hpp"
#include "core/stage_patterns.hpp"
#include "core/text_renderer.hpp"
#include "game/bg_scroller.hpp"
#include "game/menu_assets.hpp"
#include "game/menu_controller.hpp"
#include "game/menu_window.hpp"
#include "game/message_log.hpp"
#include "game/trial/gameplay_assets.hpp"
#include "game/trial/trial_session.hpp"
#include "game/vs/vs_session.hpp"
#include "translations/localization.hpp"

namespace smashset {

enum class SceneId : std::uint8_t {
    Title = 0,
    PlayModeSelect = 1,
    Option = 2,
    KeyItem = 3,
    Trial = 4,
    KeyConf = 5,
    VsMenu = 6,
    VsRule = 7,
    VsGame = 8,
    VsSetup = 9,
    VsDifficulty = 10,
};

enum class MenuAction : std::uint8_t {
    None = 0,
    OpenPlayModeSelect,
    OpenVsStub,
    OpenKeyConfStub,
    OpenOption,
    OpenSaveData,
    ExitGame,
    StartTrial,
    StartTrialStub,
    StartSpeedStub,
    StartPanicStub,
    StartGunStub,
    OpenKeyItem,
    ReturnToTitle,
    ReturnToPlayModeSelect,
    EnableDebugMode,
    EnableInfiniteItems,
    OpenKeyConf,
    StartSpeed,
    StartPanic,
    StartGun,
    OpenVsMenu,
    OpenVsRule,
    StartVsGame,
    ReturnToVsMenu,
};

/// Deferred persistence signals emitted by pure scenes (never written in debug mode).
struct SessionSaveRequests {
    bool save_game_data = false;
    bool save_key_items = false;
    bool save_forever_config = false;
    bool save_ranking = false;
    bool save_key_config = false;
};

/// Global host telemetry & mouse edge triggers processed per tick across all scenes.
struct OverlayTickInput {
    bool mouse_left_clicked = false;
    bool mouse_right_clicked = false;
    std::uint32_t measured_fps = 60;
};

/// Owns active scene state, transitions, scrolling background, log, and audio event emission.
class MenuSession {
public:
    void init(const MenuAssets& assets,
              const GameData& game_data,
              const Localization& localization,
              std::uint32_t rng_seed,
              std::vector<AudioCommand>& audio_out);

    void tick(const KeyStateTracker& keys,
              KeyConfig& key_config,
              const MenuAssets& assets,
              const GameplayAssets& gameplay_assets,
              const std::vector<StageStyle>& stage_styles,
              const StagePatterns& stage_patterns,
              GameData& game_data,
              ForeverConfig& forever_config,
              RankingData& ranking,
              KeyItemSet& key_items,
              Localization& localization,
              std::vector<AudioCommand>& audio_out,
              SessionSaveRequests& save_requests,
              const OverlayTickInput& overlay_input = {});

    void render(Framebuffer& fb,
                const MenuAssets& assets,
                const GameplayAssets& gameplay_assets,
                const GameData& game_data,
                const ForeverConfig& forever_config,
                const KeyItemSet& key_items,
                const Localization& localization,
                ITextRenderer* text_renderer = nullptr,
                std::optional<std::size_t> highlighted_hotbar_slot = std::nullopt) const noexcept;

    void refresh_description(const RankingData& ranking,
                             const KeyItemSet& key_items,
                             const Localization& localization);

    void activate_debug_mode(KeyItemSet& key_items,
                             const Localization& localization,
                             std::vector<AudioCommand>& audio_out,
                             bool play_sfx);

    void activate_infinite_items_mode(const KeyItemSet& key_items,
                                      const Localization& localization,
                                      std::vector<AudioCommand>& audio_out,
                                      bool play_sfx);

    [[nodiscard]] SceneId current_scene() const noexcept { return scene_; }
    [[nodiscard]] std::size_t current_cursor() const noexcept { return menu_.cursor(); }
    [[nodiscard]] std::size_t option_cursor() const noexcept { return option_cursor_; }

    /// Platforms where fullscreen is owned by the host (Web shell, Android) gray out OPTION -> Full Screen.
    void set_fullscreen_option_available(bool available) noexcept {
        fullscreen_option_available_ = available;
    }
    void set_save_data_available(bool available) noexcept { save_data_available_ = available; }
    void refresh_title_music(const GameData& game_data, std::vector<AudioCommand>& audio_out) {
        ensure_music(MusicTrack::Title, game_data, audio_out);
    }
    bool take_save_data_request() noexcept {
        if (last_action_ != MenuAction::OpenSaveData) {
            return false;
        }
        last_action_ = MenuAction::None;
        return true;
    }
    [[nodiscard]] bool fullscreen_option_available() const noexcept {
        return fullscreen_option_available_;
    }

    /// Platforms where the system owns full screen and the game never toggles it (Android) hide the
    /// OPTION -> Full Screen row entirely; the saved preference is left untouched.
    void set_fullscreen_option_hidden(bool hidden) noexcept { fullscreen_option_hidden_ = hidden; }
    [[nodiscard]] bool fullscreen_option_hidden() const noexcept { return fullscreen_option_hidden_; }

    /// Platforms that do not offer two-player VS yet (Android) hide VS from the title menu.
    void set_vs_mode_available(bool available) noexcept { vs_mode_available_ = available; }
    void set_vs_local_available(bool available) noexcept { vs_local_available_ = available; }
    [[nodiscard]] bool vs_mode_available() const noexcept { return vs_mode_available_; }

    /// Platforms without a keyboard to remap (Android: touch and controllers) hide KEY CONF.
    void set_key_conf_available(bool available) noexcept { key_conf_available_ = available; }
    [[nodiscard]] bool key_conf_available() const noexcept { return key_conf_available_; }

    /// Web/Android: BACKSPACE also leaves OPTION and KEY CONF (ESC may be swallowed by the browser
    /// fullscreen), OPTION gains a "Back" row, and hints mention BACKSPACE.
    void set_backspace_back_enabled(bool enabled) noexcept { backspace_back_enabled_ = enabled; }
    [[nodiscard]] bool backspace_back_enabled() const noexcept { return backspace_back_enabled_; }
    [[nodiscard]] std::size_t key_item_cursor() const noexcept { return key_item_cursor_; }
    [[nodiscard]] std::size_t key_conf_step() const noexcept { return key_conf_step_; }
    [[nodiscard]] bool is_capturing_key_conf() const noexcept {
        return scene_ == SceneId::KeyConf && key_conf_step_ < 6U;
    }
    [[nodiscard]] VsRule vs_rule() const noexcept { return vs_settings_[vs_cpu_].rule; }
    [[nodiscard]] std::int32_t vs_p1_wins() const noexcept { return vs_settings_[vs_cpu_].p1_wins; }
    [[nodiscard]] std::int32_t vs_p2_wins() const noexcept { return vs_settings_[vs_cpu_].p2_wins; }
    [[nodiscard]] bool is_menu_open() const noexcept { return menu_.is_open(); }
    [[nodiscard]] bool debug_mode() const noexcept { return debug_mode_; }
    [[nodiscard]] bool infinite_items_mode() const noexcept { return infinite_items_mode_; }
    [[nodiscard]] bool fps_overlay_enabled() const noexcept { return fps_overlay_enabled_; }
    [[nodiscard]] bool debug_spinner_enabled() const noexcept { return debug_spinner_enabled_; }
    [[nodiscard]] MenuAction last_action() const noexcept { return last_action_; }
    [[nodiscard]] bool quit_requested() const noexcept { return quit_requested_; }
    [[nodiscard]] const BgScroller& bg_scroller() const noexcept { return bg_; }
    [[nodiscard]] const MessageLog& message_log() const noexcept {
        if (scene_ == SceneId::Trial) {
            return trial_.message_log();
        }
        if (scene_ == SceneId::VsGame) {
            return vs_.message_log();
        }
        return log_;
    }
    [[nodiscard]] std::optional<MusicTrack> active_music() const noexcept { return active_music_; }
    [[nodiscard]] const TrialSession& trial_session() const noexcept { return trial_; }
    [[nodiscard]] TrialSession& mutable_trial_session() noexcept { return trial_; }
    [[nodiscard]] const VsSession& vs_session() const noexcept { return vs_; }
    [[nodiscard]] VsSession& mutable_vs_session() noexcept { return vs_; }

private:
    void enter_title(const MenuAssets& assets,
                     const GameData& game_data,
                     const Localization& localization,
                     std::vector<AudioCommand>& audio_out);

    void enter_play_mode_select(const MenuAssets& assets,
                                const GameData& game_data,
                                const RankingData& ranking,
                                const Localization& localization,
                                std::vector<AudioCommand>& audio_out);

    void enter_option(const MenuAssets& assets,
                      const GameData& game_data,
                      const Localization& localization,
                      std::vector<AudioCommand>& audio_out);

    void enter_key_item(const MenuAssets& assets,
                        const GameData& game_data,
                        const KeyItemSet& key_items,
                        const Localization& localization,
                        std::vector<AudioCommand>& audio_out);

    void enter_key_conf(const MenuAssets& assets,
                        const GameData& game_data,
                        const Localization& localization,
                        std::vector<AudioCommand>& audio_out);

    void enter_vs_menu(const MenuAssets& assets,
                       const GameData& game_data,
                       std::vector<AudioCommand>& audio_out);

    void enter_vs_setup(const GameData& game_data,
                        const Localization& localization,
                        std::vector<AudioCommand>& audio_out);
    void enter_vs_difficulty();
    void enter_vs_rule(const MenuAssets& assets,
                       const GameData& game_data,
                       const Localization& localization,
                       std::vector<AudioCommand>& audio_out);

    void enter_vs_game(const MenuAssets& assets,
                       const GameplayAssets& gameplay_assets,
                       const std::vector<StageStyle>& stage_styles,
                       const StagePatterns& stage_patterns,
                       const GameData& game_data,
                       std::vector<AudioCommand>& audio_out);

    void ensure_music(MusicTrack track,
                      const GameData& game_data,
                      std::vector<AudioCommand>& audio_out);

    enum class TitleEntry : std::uint8_t { Play, Vs, KeyConf, Option, SaveData, Exit };
    enum class OptionRow : std::uint8_t { Sight, Bgm, Draw, Fullscreen, Language, Back };

    /// Title menu entry shown at `cursor` (VS may be hidden by the platform).
    [[nodiscard]] TitleEntry title_entry_at(std::size_t cursor) const noexcept;
    /// Number of OPTION rows shown (Full Screen may be hidden, Back may be added by the platform).
    [[nodiscard]] std::size_t option_row_count() const noexcept;
    /// OPTION row shown at `cursor`.
    [[nodiscard]] OptionRow option_row_at(std::size_t cursor) const noexcept;

    void push_title_description(std::size_t cursor, const Localization& localization);
    void push_play_mode_description(std::size_t cursor,
                                    const RankingData& ranking,
                                    const Localization& localization);
    void push_option_description(std::size_t cursor, const Localization& localization);
    void push_key_item_description(std::size_t item_index,
                                   const KeyItemSet& key_items,
                                   const Localization& localization);
    void push_key_conf_intro(const Localization& localization);
    void push_key_conf_menu_description(std::size_t cursor, const Localization& localization);
    void push_vs_menu_description(std::size_t cursor, const Localization& localization);
    void push_vs_rule_description(std::size_t cursor, const Localization& localization);

    void handle_title_confirm(std::size_t index,
                              const MenuAssets& assets,
                              const GameData& game_data,
                              const RankingData& ranking,
                              const Localization& localization,
                              std::vector<AudioCommand>& audio_out);

    void handle_play_mode_confirm(std::size_t index,
                                  const MenuAssets& assets,
                                  const GameplayAssets& gameplay_assets,
                                  const std::vector<StageStyle>& stage_styles,
                                  const StagePatterns& stage_patterns,
                                  const GameData& game_data,
                                  const RankingData& ranking,
                                  const KeyItemSet& key_items,
                                  const Localization& localization,
                                  std::vector<AudioCommand>& audio_out);

    void tick_option(const KeyStateTracker& keys,
                     const KeyConfig& key_config,
                     const MenuAssets& assets,
                     GameData& game_data,
                     ForeverConfig& forever_config,
                     Localization& localization,
                     std::vector<AudioCommand>& audio_out,
                     SessionSaveRequests& save_requests);

    void tick_key_item(const KeyStateTracker& keys,
                       const KeyConfig& key_config,
                       const MenuAssets& assets,
                       const GameData& game_data,
                       const RankingData& ranking,
                       KeyItemSet& key_items,
                       const Localization& localization,
                       std::vector<AudioCommand>& audio_out,
                       SessionSaveRequests& save_requests);

    void tick_key_conf(const KeyStateTracker& keys,
                       KeyConfig& key_config,
                       const MenuAssets& assets,
                       const GameData& game_data,
                       const Localization& localization,
                       std::vector<AudioCommand>& audio_out,
                       SessionSaveRequests& save_requests);

    void tick_vs_menu(const KeyStateTracker& keys,
                      const KeyConfig& key_config,
                      const MenuAssets& assets,
                      const GameplayAssets& gameplay_assets,
                      const std::vector<StageStyle>& stage_styles,
                      const StagePatterns& stage_patterns,
                      const GameData& game_data,
                      const Localization& localization,
                      std::vector<AudioCommand>& audio_out);

    void tick_vs_rule(const KeyStateTracker& keys,
                      const KeyConfig& key_config,
                      const GameData& game_data,
                      const Localization& localization,
                      std::vector<AudioCommand>& audio_out);

    void render_option(Framebuffer& fb,
                       const MenuAssets& assets,
                       const GameData& game_data,
                       const ForeverConfig& forever_config,
                       const Localization& localization,
                       ITextRenderer* text_renderer) const noexcept;

    void push_active_log(TextKey key, const Localization& localization);

    void render_key_item(Framebuffer& fb,
                         const MenuAssets& assets,
                         const GameData& game_data,
                         const KeyItemSet& key_items,
                         const Localization& localization,
                         ITextRenderer* text_renderer,
                         std::optional<std::size_t> highlighted_hotbar_slot) const noexcept;

    void render_key_conf(Framebuffer& fb,
                         const MenuAssets& assets,
                         const GameData& game_data,
                         const Localization& localization,
                         ITextRenderer* text_renderer) const noexcept;

    [[nodiscard]] std::uint32_t next_random() noexcept;

    SceneId scene_ = SceneId::Title;
    bool save_data_available_ = false;
    MenuAction last_action_ = MenuAction::None;
    bool quit_requested_ = false;
    bool debug_mode_ = false;
    bool infinite_items_mode_ = false;
    BgScroller bg_;
    MessageLog log_;
    MenuController menu_;
    TrialSession trial_;
    VsSession vs_;
    DebugCheatDetector debug_detector_;
    DebugCheatDetector infinite_items_detector_{
        std::span<const std::uint8_t>(kInfiniteItemsCheatSequence)};
    WindowRect saved_window_rect_{320, 240, 0, 0};
    std::optional<MusicTrack> active_music_;
    std::size_t option_cursor_ = 0;
    bool fullscreen_option_available_ = true;
    bool fullscreen_option_hidden_ = false;
    bool vs_mode_available_ = true;
    bool key_conf_available_ = true;
    bool backspace_back_enabled_ = false;
    std::size_t key_item_cursor_ = 0;
    std::int32_t key_item_repeat_timer_ = 0;
    std::uint32_t key_item_cursor_anim_ = 0;
    std::size_t key_conf_step_ = 0;
    std::array<std::uint8_t, 6> key_conf_captured_{};
    bool key_conf_release_armed_ = false;
    struct VsSettings {
        VsRule rule = VsRule::Normal;
        std::int32_t p1_wins = 0;
        std::int32_t p2_wins = 0;
    };
    std::array<VsSettings, 2> vs_settings_{};
    smashset::VsDifficulty vs_difficulty_ = smashset::VsDifficulty::Normal;
    bool vs_cpu_ = false;
    bool vs_local_available_ = true;
    bool fps_overlay_enabled_ = false;
    bool debug_spinner_enabled_ = false;
    std::uint32_t displayed_fps_ = 60;
    std::uint32_t debug_blink_frame_ = 0;
    std::uint32_t rng_state_ = 0x534D5348U;
};

}  // namespace smashset
