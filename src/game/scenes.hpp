#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "core/audio_events.hpp"
#include "core/framebuffer.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "core/localization.hpp"
#include "core/ranking.hpp"
#include "core/text_renderer.hpp"
#include "game/bg_scroller.hpp"
#include "game/menu_assets.hpp"
#include "game/menu_controller.hpp"
#include "game/menu_window.hpp"
#include "game/message_log.hpp"

namespace smashset {

enum class SceneId : std::uint8_t {
    Title = 0,
    PlayModeSelect = 1,
};

enum class MenuAction : std::uint8_t {
    None = 0,
    OpenPlayModeSelect,
    OpenVsStub,
    OpenKeyConfStub,
    OpenOptionStub,
    ExitGame,
    StartTrialStub,
    StartSpeedStub,
    StartPanicStub,
    StartGunStub,
    OpenKeyItemStub,
    ReturnToTitle,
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
              const GameData& game_data,
              const RankingData& ranking,
              Localization& localization,
              std::vector<AudioCommand>& audio_out);

    void render(Framebuffer& fb,
                const MenuAssets& assets,
                const GameData& game_data,
                const Localization& localization,
                ITextRenderer* text_renderer = nullptr) const noexcept;

    void refresh_description(const RankingData& ranking, const Localization& localization);

    [[nodiscard]] SceneId current_scene() const noexcept { return scene_; }
    [[nodiscard]] std::size_t current_cursor() const noexcept { return menu_.cursor(); }
    [[nodiscard]] bool is_menu_open() const noexcept { return menu_.is_open(); }
    [[nodiscard]] MenuAction last_action() const noexcept { return last_action_; }
    [[nodiscard]] bool quit_requested() const noexcept { return quit_requested_; }
    [[nodiscard]] const BgScroller& bg_scroller() const noexcept { return bg_; }
    [[nodiscard]] const MessageLog& message_log() const noexcept { return log_; }
    [[nodiscard]] std::optional<MusicTrack> active_music() const noexcept { return active_music_; }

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

    void ensure_music(MusicTrack track,
                      const GameData& game_data,
                      std::vector<AudioCommand>& audio_out);

    void push_title_description(std::size_t cursor, const Localization& localization);
    void push_play_mode_description(std::size_t cursor,
                                    const RankingData& ranking,
                                    const Localization& localization);

    void handle_title_confirm(std::size_t index,
                              const MenuAssets& assets,
                              const GameData& game_data,
                              const RankingData& ranking,
                              const Localization& localization,
                              std::vector<AudioCommand>& audio_out);

    void handle_play_mode_confirm(std::size_t index,
                                  const MenuAssets& assets,
                                  const GameData& game_data,
                                  const Localization& localization,
                                  std::vector<AudioCommand>& audio_out);

    [[nodiscard]] std::uint32_t next_random() noexcept;

    SceneId scene_ = SceneId::Title;
    MenuAction last_action_ = MenuAction::None;
    bool quit_requested_ = false;
    BgScroller bg_;
    MessageLog log_;
    MenuController menu_;
    WindowRect saved_window_rect_{320, 240, 0, 0};
    std::optional<MusicTrack> active_music_;
    std::uint32_t rng_state_ = 0x534D5348U;
};

}  // namespace smashset
