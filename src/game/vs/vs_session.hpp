#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "core/audio_events.hpp"
#include "core/framebuffer.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "core/palette_config.hpp"
#include "core/stage_patterns.hpp"
#include "core/text_renderer.hpp"
#include "game/bg_scroller.hpp"
#include "game/menu_assets.hpp"
#include "game/menu_controller.hpp"
#include "game/message_log.hpp"
#include "game/trial/gameplay_assets.hpp"
#include "game/trial/stage_generator.hpp"
#include "game/trial/trial_effects.hpp"
#include "game/trial/trial_types.hpp"
#include "game/vs/vs_cpu.hpp"
#include "game/vs/vs_prediction.hpp"
#include "translations/localization.hpp"

namespace smashset {

inline constexpr double kP2BarX = 0.0;
inline constexpr double kP2SightAnchorX = 12.0;
inline constexpr double kSightP2CenterAngle = 0.5 * kPi;
inline constexpr double kSightP2MinAngle = 0.125 * kPi;
inline constexpr double kSightP2MaxAngle = 0.875 * kPi;

enum class VsRule : std::uint8_t {
    Normal = 0,
    Speed = 1,
    Panic = 2,
    Gun = 3,
    Survival = 4,
};

inline constexpr std::size_t kVsRuleCount = 5;

[[nodiscard]] constexpr std::string_view vs_rule_name(VsRule rule) noexcept {
    switch (rule) {
        case VsRule::Speed: return "SPEED";
        case VsRule::Panic: return "PANIC";
        case VsRule::Gun: return "GUN";
        case VsRule::Survival: return "SURVIVAL";
        case VsRule::Normal:
        default: return "NORMAL";
    }
}

/// Renders CVsHud (`FontM1.bmp` at origin `(400, 30)`) across all 3 VS scenes (0x004079cd).
void draw_vs_hud(Framebuffer& fb,
                 const BitmapFont& font_m1,
                 VsRule rule,
                 std::int32_t p1_wins,
                 std::int32_t p2_wins,
                 bool cpu = false) noexcept;

enum class VsPhase : std::uint8_t {
    Playing = 0,
    P1Win = 1,
    P2Win = 2,
    Draw = 3,
    PausedAbort = 5,
};

struct VsUpdateResult {
    bool request_exit = false;
    bool restarted = false;
};

/// Pure C++20 Versus state machine (`CVsGameScene` / `CVsField`).
class VsSession {
public:
    void init(VsRule rule,
              const MenuAssets& menu_assets,
              const GameplayAssets& gameplay_assets,
              const std::vector<StageStyle>& styles,
              const StagePatterns& patterns,
              const GameData& game_data,
              std::uint32_t rng_seed,
              std::optional<MusicTrack>& active_music,
              std::vector<AudioCommand>& audio_out,
              std::optional<VsDifficulty> cpu_difficulty = std::nullopt);

    void tick(const KeyStateTracker& keys,
              const KeyConfig& key_config,
              const MenuAssets& menu_assets,
              const GameplayAssets& gameplay_assets,
              const std::vector<StageStyle>& styles,
              const StagePatterns& patterns,
              const GameData& game_data,
              const Localization& localization,
              std::int32_t& p1_wins,
              std::int32_t& p2_wins,
              std::optional<MusicTrack>& active_music,
              std::vector<AudioCommand>& audio_out,
              VsUpdateResult& result_out);

    void render(Framebuffer& fb,
                const MenuAssets& menu_assets,
                const GameplayAssets& gameplay_assets,
                const GameData& game_data,
                std::int32_t p1_wins,
                std::int32_t p2_wins,
                ITextRenderer* text_renderer = nullptr) const noexcept;

    void push_notice(TextKey key,
                     const Localization& localization,
                     TextColor color = TextColor::White);

    [[nodiscard]] bool has_cpu() const noexcept { return cpu_difficulty_.has_value(); }
    [[nodiscard]] std::optional<VsTileContact> trace_tiles(
        double x, double y, double vx, double vy, double radius) const noexcept;
    [[nodiscard]] VsRule rule() const noexcept { return rule_; }
    [[nodiscard]] VsPhase phase() const noexcept { return phase_; }
    [[nodiscard]] MusicTrack bgm_track() const noexcept { return bgm_track_; }
    [[nodiscard]] std::int32_t scene_ticks() const noexcept { return scene_ticks_; }
    [[nodiscard]] const PaddleState& p1_paddle() const noexcept { return p1_; }
    [[nodiscard]] PaddleState& mutable_p1_paddle() noexcept { return p1_; }
    [[nodiscard]] const PaddleState& p2_paddle() const noexcept { return p2_; }
    [[nodiscard]] PaddleState& mutable_p2_paddle() noexcept { return p2_; }
    [[nodiscard]] const std::vector<Ball>& balls() const noexcept { return balls_; }
    [[nodiscard]] std::vector<Ball>& mutable_balls() noexcept { return balls_; }
    [[nodiscard]] const std::vector<Bullet>& bullets() const noexcept { return bullets_; }
    [[nodiscard]] const std::vector<FallingItem>& items() const noexcept { return items_; }
    [[nodiscard]] const EffectList& lower_effects() const noexcept { return lower_effects_; }
    [[nodiscard]] const EffectList& upper_effects() const noexcept { return upper_effects_; }
    [[nodiscard]] const MessageLog& message_log() const noexcept { return log_; }
    [[nodiscard]] const MenuController& end_menu() const noexcept { return end_menu_; }
    [[nodiscard]] const FieldTile& tile(std::int32_t col, std::int32_t row) const noexcept {
        return grid_[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)];
    }
    [[nodiscard]] FieldTile& mutable_tile(std::int32_t col, std::int32_t row) noexcept {
        return grid_[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)];
    }

    // Deterministic test helpers.
    void spawn_falling_item_for_test(std::int32_t item_id,
                                     double x,
                                     double y,
                                     std::int32_t pattern,
                                     std::int32_t dir);
    void spawn_item_box_for_test();

private:
    void build_stage(const GameplayAssets& gameplay_assets,
                     const std::vector<StageStyle>& styles,
                     const StagePatterns& patterns);

    void update_vs_bgm(const GameData& game_data,
                       std::optional<MusicTrack>& active_music,
                       std::vector<AudioCommand>& audio_out) const;

    void log_localized(TextKey key,
                       const Localization& localization,
                       TextColor color = TextColor::White);

    static void add_paddle_life(PaddleState& p,
                                std::int32_t delta,
                                std::vector<AudioCommand>& audio_out) noexcept;
    static void activate_gauge(PaddleState& p, GaugeKind kind) noexcept;
    static void cancel_ball_smash(Ball& ball) noexcept;
    static void set_ball_smash(Ball& ball) noexcept;
    static void set_ball_speed(Ball& ball, double speed) noexcept;
    static void ensure_min_ball_speed(Ball& ball, double min_speed) noexcept;

    // Implemented in vs_physics.cpp
    void tick_paddles(const KeyStateTracker& keys,
                      const KeyConfig& key_config,
                      const GameData& game_data,
                      const Localization& localization,
                      std::vector<AudioCommand>& audio_out);
    void tick_player_paddle(std::int32_t player_id,
                            PaddleState& p,
                            VsPaddleCommands commands,
                            const Localization& localization,
                            std::vector<AudioCommand>& audio_out);
    void tick_tiles_and_item_box(std::vector<AudioCommand>& audio_out);
    void tick_balls_and_bullets(const Localization& localization,
                                std::vector<AudioCommand>& audio_out);
    void tick_falling_items(const Localization& localization,
                            std::vector<AudioCommand>& audio_out);
    void apply_falling_item_effect(std::int32_t player_id,
                                   PaddleState& p,
                                   std::int32_t item_id,
                                   const Localization& localization,
                                   std::vector<AudioCommand>& audio_out);
    void spawn_item_with_pattern(double x,
                                 double y,
                                 std::int32_t item_id,
                                 std::int32_t pattern,
                                 std::int32_t dir,
                                 std::vector<AudioCommand>* audio_out);
    void spawn_random_item(double x,
                           double y,
                           std::int32_t item_id,
                           std::int32_t dir,
                           std::vector<AudioCommand>* audio_out);
    void spawn_item_box_drops(std::int32_t dir, std::vector<AudioCommand>& audio_out);
    void spawn_panic_slider_items(std::int32_t hit_player_id,
                                  double ball_y,
                                  bool positive,
                                  std::vector<AudioCommand>& audio_out);
    void on_tile_hit_by_ball(FieldTile& tile,
                             Ball& ball,
                             std::int32_t face,
                             const Localization& localization,
                             std::vector<AudioCommand>& audio_out);
    void on_slider_ball_hit(Ball& ball,
                            std::int32_t face,
                            std::int32_t slider_player,
                            const Localization& localization,
                            std::vector<AudioCommand>& audio_out);

    VsCpu cpu_;
    std::optional<VsDifficulty> cpu_difficulty_;
    VsRule rule_ = VsRule::Normal;
    VsPhase phase_ = VsPhase::Playing;
    MusicTrack bgm_track_ = MusicTrack::Bgm1;
    std::int32_t stage_style_index_ = 0;
    std::int32_t floor_pattern_index_ = 0;
    std::int32_t scene_ticks_ = 0;
    std::int32_t anim_tick_ = 0;
    std::uint64_t total_ticks_ = 0;
    std::int32_t survival_tick_ = 0;
    std::int32_t survival_interval_ = 55;
    bool round_end_processed_ = false;

    PaddleState p1_;
    PaddleState p2_;
    std::array<std::array<FieldTile, kFieldRows>, kFieldCols> grid_{};
    std::vector<Ball> balls_;
    std::vector<Bullet> bullets_;
    std::vector<FallingItem> items_;
    EffectList lower_effects_;
    EffectList upper_effects_;

    BgScroller bg_;
    MessageLog log_;
    MenuController end_menu_;
    std::optional<MusicTrack> paused_music_;
    TrialRng rng_{0x534D5348U};
};

}  // namespace smashset
