#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "core/audio_events.hpp"
#include "core/debug_cheat.hpp"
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
#include "translations/localization.hpp"

namespace smashset {

enum class SceneId : std::uint8_t {
    Title = 0,
    PlayModeSelect = 1,
    Option = 2,
    KeyItem = 3,
    Trial = 4,
};

enum class MenuAction : std::uint8_t {
    None = 0,
    OpenPlayModeSelect,
    OpenVsStub,
    OpenKeyConfStub,
    OpenOption,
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
};

/// Deferred persistence signals emitted by pure scenes (never written in debug mode).
struct SessionSaveRequests {
    bool save_game_data = false;
    bool save_key_items = false;
    bool save_forever_config = false;
    bool save_ranking = false;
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
              const KeyConfig& key_config,
              const MenuAssets& assets,
              const GameplayAssets& gameplay_assets,
              const std::vector<StageStyle>& stage_styles,
              const StagePatterns& stage_patterns,
              GameData& game_data,
              RankingData& ranking,
              KeyItemSet& key_items,
              Localization& localization,
              std::vector<AudioCommand>& audio_out,
              SessionSaveRequests& save_requests);

    void render(Framebuffer& fb,
                const MenuAssets& assets,
                const GameplayAssets& gameplay_assets,
                const GameData& game_data,
                const KeyItemSet& key_items,
                const Localization& localization,
                ITextRenderer* text_renderer = nullptr) const noexcept;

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
    [[nodiscard]] std::size_t key_item_cursor() const noexcept { return key_item_cursor_; }
    [[nodiscard]] bool is_menu_open() const noexcept { return menu_.is_open(); }
    [[nodiscard]] bool debug_mode() const noexcept { return debug_mode_; }
    [[nodiscard]] bool infinite_items_mode() const noexcept { return infinite_items_mode_; }
    [[nodiscard]] MenuAction last_action() const noexcept { return last_action_; }
    [[nodiscard]] bool quit_requested() const noexcept { return quit_requested_; }
    [[nodiscard]] const BgScroller& bg_scroller() const noexcept { return bg_; }
    [[nodiscard]] const MessageLog& message_log() const noexcept {
        return (scene_ == SceneId::Trial) ? trial_.message_log() : log_;
    }
    [[nodiscard]] std::optional<MusicTrack> active_music() const noexcept { return active_music_; }
    [[nodiscard]] const TrialSession& trial_session() const noexcept { return trial_; }
    [[nodiscard]] TrialSession& mutable_trial_session() noexcept { return trial_; }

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

    void ensure_music(MusicTrack track,
                      const GameData& game_data,
                      std::vector<AudioCommand>& audio_out);

    void push_title_description(std::size_t cursor, const Localization& localization);
    void push_play_mode_description(std::size_t cursor,
                                    const RankingData& ranking,
                                    const Localization& localization);
    void push_option_description(std::size_t cursor, const Localization& localization);
    void push_key_item_description(std::size_t item_index,
                                   const KeyItemSet& key_items,
                                   const Localization& localization);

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
                     const Localization& localization,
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

    void render_option(Framebuffer& fb,
                       const MenuAssets& assets,
                       const GameData& game_data,
                       const Localization& localization,
                       ITextRenderer* text_renderer) const noexcept;

    void render_key_item(Framebuffer& fb,
                         const MenuAssets& assets,
                         const GameData& game_data,
                         const KeyItemSet& key_items,
                         const Localization& localization,
                         ITextRenderer* text_renderer) const noexcept;

    [[nodiscard]] std::uint32_t next_random() noexcept;

    SceneId scene_ = SceneId::Title;
    MenuAction last_action_ = MenuAction::None;
    bool quit_requested_ = false;
    bool debug_mode_ = false;
    bool infinite_items_mode_ = false;
    BgScroller bg_;
    MessageLog log_;
    MenuController menu_;
    TrialSession trial_;
    DebugCheatDetector debug_detector_;
    DebugCheatDetector infinite_items_detector_{
        std::span<const std::uint8_t>(kInfiniteItemsCheatSequence)};
    WindowRect saved_window_rect_{320, 240, 0, 0};
    std::optional<MusicTrack> active_music_;
    std::size_t option_cursor_ = 0;
    std::size_t key_item_cursor_ = 0;
    std::int32_t key_item_repeat_timer_ = 0;
    std::uint32_t key_item_cursor_anim_ = 0;
    std::uint32_t debug_blink_frame_ = 0;
    std::uint32_t rng_state_ = 0x534D5348U;
};

}  // namespace smashset
