#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "core/audio_events.hpp"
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
#include "game/message_log.hpp"
#include "game/trial/gameplay_assets.hpp"
#include "game/trial/stage_generator.hpp"
#include "game/trial/trial_effects.hpp"
#include "game/trial/trial_types.hpp"
#include "translations/localization.hpp"

namespace smashset {

struct TrialUpdateResult {
    bool request_exit = false;
    bool save_ranking = false;
    bool save_key_items = false;
    bool restarted = false;
};

/// Pure C++20 gameplay state machine for 1P TRIAL mode (Stages 1..30+ & all bosses).
class TrialSession {
public:
    void init(const MenuAssets& menu_assets,
              const GameplayAssets& gameplay_assets,
              const std::vector<StageStyle>& styles,
              const StagePatterns& patterns,
              const RankingData& ranking,
              const KeyItemSet& key_items,
              const GameData& game_data,
              const Localization& localization,
              bool debug_mode,
              std::uint32_t rng_seed,
              std::optional<MusicTrack>& active_music,
              std::vector<AudioCommand>& audio_out,
              SinglePlayMode mode = SinglePlayMode::Trial);

    void tick(const KeyStateTracker& keys,
              const KeyConfig& key_config,
              const MenuAssets& menu_assets,
              const GameplayAssets& gameplay_assets,
              const std::vector<StageStyle>& styles,
              const StagePatterns& patterns,
              const GameData& game_data,
              RankingData& ranking,
              KeyItemSet& key_items,
              const Localization& localization,
              bool debug_mode,
              std::optional<MusicTrack>& active_music,
              std::vector<AudioCommand>& audio_out,
              TrialUpdateResult& result_out);

    void render(Framebuffer& fb,
                const MenuAssets& menu_assets,
                const GameplayAssets& gameplay_assets,
                const GameData& game_data,
                const KeyItemSet& key_items,
                ITextRenderer* text_renderer = nullptr,
                std::optional<std::size_t> highlighted_hotbar_slot = std::nullopt) const noexcept;

    // Inspection & cheat accessors for headless simulation tests and host hooks.
    void set_infinite_items(bool enabled) noexcept { infinite_items_ = enabled; }
    [[nodiscard]] bool infinite_items() const noexcept { return infinite_items_; }
    void refill_charges_for_infinite_items(const KeyItemSet& key_items) noexcept;
    void push_notice(TextKey key,
                     const Localization& localization,
                     TextColor color = TextColor::Yellow);

    [[nodiscard]] SinglePlayMode mode() const noexcept { return mode_; }
    [[nodiscard]] TrialPhase phase() const noexcept { return phase_; }
    [[nodiscard]] std::int32_t current_stage() const noexcept { return current_stage_; }
    [[nodiscard]] std::int32_t target_stages() const noexcept { return target_stages_; }
    [[nodiscard]] std::int32_t score() const noexcept { return score_; }
    [[nodiscard]] std::int32_t stage_timer() const noexcept { return stage_timer_; }
    [[nodiscard]] std::int32_t scene_ticks() const noexcept { return scene_ticks_; }
    [[nodiscard]] std::int32_t key_item_drop_lockout() const noexcept {
        return key_item_drop_lockout_;
    }
    [[nodiscard]] const StageGenerationOutput& stage_info() const noexcept { return stage_info_; }
    [[nodiscard]] const PaddleState& paddle() const noexcept { return paddle_; }
    [[nodiscard]] PaddleState& mutable_paddle() noexcept { return paddle_; }
    [[nodiscard]] const std::vector<Ball>& balls() const noexcept { return balls_; }
    [[nodiscard]] std::vector<Ball>& mutable_balls() noexcept { return balls_; }
    [[nodiscard]] const std::vector<Bullet>& bullets() const noexcept { return bullets_; }
    [[nodiscard]] const std::vector<FallingItem>& items() const noexcept { return items_; }
    [[nodiscard]] const std::vector<EnemyEntity>& enemies() const noexcept { return enemies_; }
    [[nodiscard]] const EffectList& upper_effects() const noexcept { return upper_effects_; }
    [[nodiscard]] const EffectList& lower_effects() const noexcept { return lower_effects_; }
    [[nodiscard]] const MessageLog& message_log() const noexcept { return log_; }
    [[nodiscard]] const TrialHud& hud() const noexcept { return hud_; }
    [[nodiscard]] const MenuController& end_menu() const noexcept { return end_menu_; }
    [[nodiscard]] const std::array<std::int32_t, kKeyItemCount>& remaining_charges() const noexcept {
        return remaining_charges_;
    }
    [[nodiscard]] const FieldTile& tile(std::int32_t col, std::int32_t row) const noexcept {
        return grid_[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)];
    }
    [[nodiscard]] FieldTile& mutable_tile(std::int32_t col, std::int32_t row) noexcept {
        return grid_[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)];
    }

    // Counts matching original globals DAT_0049396c, DAT_004939bc, DAT_0049386c, etc.
    [[nodiscard]] std::int32_t remaining_marble_count() const noexcept;
    [[nodiscard]] std::int32_t remaining_breakable_block_count() const noexcept;
    [[nodiscard]] std::int32_t remaining_goki_block_count() const noexcept;
    [[nodiscard]] std::int32_t remaining_boss_count() const noexcept;
    [[nodiscard]] std::int32_t active_key_item_pickup_count() const noexcept;
    [[nodiscard]] std::int32_t total_movable_count() const noexcept;

    // Scripted / deterministic test helpers (keep production flow cleanly driven).
    void jump_to_stage_for_test(std::int32_t stage,
                                const GameplayAssets& gameplay_assets,
                                const std::vector<StageStyle>& styles,
                                const StagePatterns& patterns,
                                const KeyItemSet& key_items,
                                const Localization& localization,
                                SinglePlayMode mode = SinglePlayMode::Trial);
    void spawn_falling_item_for_test(std::int32_t item_id,
                                     double x,
                                     double y,
                                     std::int32_t pattern,
                                     std::int32_t dir = 1,
                                     std::int32_t hidden_flag_slot = -1);
    void explode_at_for_test(std::int32_t col,
                             std::int32_t row,
                             const Localization& localization,
                             std::vector<AudioCommand>& audio_out,
                             const KeyItemSet& key_items = KeyItemSet{});

private:
    void load_stage(std::int32_t stage,
                    const GameplayAssets& gameplay_assets,
                    const std::vector<StageStyle>& styles,
                    const StagePatterns& patterns,
                    const KeyItemSet& key_items,
                    const Localization& localization);

    void update_trial_bgm(const GameData& game_data,
                          std::optional<MusicTrack>& active_music,
                          std::vector<AudioCommand>& audio_out) const;

    void add_score(std::int32_t delta) noexcept;
    void add_paddle_life(std::int32_t delta, std::vector<AudioCommand>& audio_out) noexcept;
    void activate_gauge(GaugeKind kind) noexcept;
    void cancel_ball_smash(Ball& ball) const noexcept;
    void set_ball_smash(Ball& ball) noexcept;
    void set_ball_speed(Ball& ball, double speed) const noexcept;
    void ensure_min_ball_speed(Ball& ball, double min_speed) const noexcept;

    // Implemented in trial_physics.cpp
    void tick_paddle_and_sight(const KeyStateTracker& keys,
                               const KeyConfig& key_config,
                               const GameData& game_data,
                               const Localization& localization,
                               std::vector<AudioCommand>& audio_out);
    void tick_tiles_and_blocks(const KeyItemSet& key_items,
                               const Localization& localization,
                               std::vector<AudioCommand>& audio_out);
    void tick_balls_and_bullets(const KeyItemSet& key_items,
                                const Localization& localization,
                                std::vector<AudioCommand>& audio_out);
    void explode_at(std::int32_t col,
                    std::int32_t row,
                    const KeyItemSet& key_items,
                    const Localization& localization,
                    std::vector<AudioCommand>& audio_out);
    void on_tile_hit_by_ball(FieldTile& tile,
                             Ball& ball,
                             std::int32_t face,
                             const KeyItemSet& key_items,
                             const Localization& localization,
                             std::vector<AudioCommand>& audio_out);
    void on_tile_hit_by_bullet(FieldTile& tile,
                               Bullet& bullet,
                               std::int32_t face,
                               const KeyItemSet& key_items,
                               const Localization& localization,
                               std::vector<AudioCommand>& audio_out);
    void on_slider_ball_hit(Ball& ball,
                            std::int32_t face,
                            std::int32_t slider_player,
                            const KeyItemSet& key_items,
                            const Localization& localization,
                            std::vector<AudioCommand>& audio_out);

    // Implemented in trial_items.cpp
    void tick_hotbar_keys(const KeyStateTracker& keys,
                          KeyItemSet& key_items,
                          const Localization& localization,
                          std::vector<AudioCommand>& audio_out);
    void tick_falling_items(KeyItemSet& key_items,
                            const Localization& localization,
                            std::vector<AudioCommand>& audio_out);
    void apply_falling_item_effect(std::int32_t item_id,
                                   const Localization& localization,
                                   std::vector<AudioCommand>& audio_out);
    void collect_key_item_pickup(std::int32_t key_idx,
                                 std::int32_t hidden_flag_slot,
                                 KeyItemSet& key_items,
                                 const Localization& localization,
                                 std::vector<AudioCommand>& audio_out);
    void spawn_random_item(double x,
                           double y,
                           std::int32_t item_id,
                           std::int32_t dir,
                           std::vector<AudioCommand>* audio_out);
    void spawn_item_with_pattern(double x,
                                 double y,
                                 std::int32_t item_id,
                                 std::int32_t pattern,
                                 std::int32_t dir,
                                 std::int32_t hidden_flag_slot,
                                 std::vector<AudioCommand>* audio_out);
    void spawn_block_normal_drop(double x,
                                 double y,
                                 const KeyItemSet& key_items,
                                 std::vector<AudioCommand>& audio_out);
    void spawn_plus_item_drop(double x, double y, std::vector<AudioCommand>& audio_out);
    void spawn_minus_item_burst(double x, double y, std::vector<AudioCommand>& audio_out);
    void drop_boss_reward(std::int32_t reward_id,
                          double x,
                          double y,
                          const KeyItemSet& key_items,
                          std::vector<AudioCommand>& audio_out);
    void check_hidden_milestones(const KeyItemSet& key_items,
                                 std::int32_t active_pickups,
                                 const Localization& localization,
                                 std::vector<AudioCommand>& audio_out);
    void spawn_hotbar_particles(std::size_t key_idx) noexcept;
    void on_marble_broken(const Block& marble,
                          std::int32_t col,
                          std::int32_t row,
                          const KeyItemSet& key_items,
                          std::vector<AudioCommand>& audio_out);

    // Implemented in trial_bosses.cpp
    void tick_enemies(const KeyItemSet& key_items,
                      const Localization& localization,
                      std::vector<AudioCommand>& audio_out);
    void resolve_enemy_sphere_hits(const KeyItemSet& key_items,
                                   const Localization& localization,
                                   std::vector<AudioCommand>& audio_out);
    void on_enemy_hit_by_ball(EnemyEntity& enemy,
                              Ball& ball,
                              const Localization& localization,
                              std::vector<AudioCommand>& audio_out);
    void on_enemy_hit_by_bullet(EnemyEntity& enemy,
                                const Localization& localization,
                                std::vector<AudioCommand>& audio_out);
    void on_enemy_bombed(EnemyEntity& enemy,
                         const Localization& localization,
                         std::vector<AudioCommand>& audio_out);
    void on_enemy_defeated(EnemyEntity& enemy,
                           const KeyItemSet& key_items,
                           const Localization& localization,
                           std::vector<AudioCommand>& audio_out);
    void tick_time_over(const KeyItemSet& key_items,
                        const Localization& localization,
                        std::vector<AudioCommand>& audio_out);

    void log_localized(TextKey key,
                       const Localization& localization,
                       TextColor color = TextColor::White);

    [[nodiscard]] std::int32_t item_drop_denom_for_stage() const noexcept;
    [[nodiscard]] std::int32_t max_active_items_for_stage() const noexcept;

    SinglePlayMode mode_ = SinglePlayMode::Trial;
    TrialPhase phase_ = TrialPhase::Playing;
    std::int32_t current_stage_ = 1;
    std::int32_t target_stages_ = kTrialTargetStagesDefault;
    std::int32_t score_ = 0;
    std::int32_t stage_timer_ = kNormalStageTimeLimitFrames;
    std::int32_t scene_ticks_ = 0;
    std::int32_t phase_ticks_ = 0;
    std::uint64_t total_ticks_ = 0;
    std::int32_t key_item_drop_lockout_ = 2;

    bool all_clear_bonus_awarded_ = false;
    bool milestone_500k_triggered_ = false;
    bool milestone_1m_triggered_ = false;
    bool goki_all_clear_triggered_ = false;
    bool stage_had_goki_ = false;
    bool ryman4_wait_state_ = true;
    bool stage_end_processed_ = false;
    bool time_over_item_miss_dropped_ = false;
    bool infinite_items_ = false;

    std::array<std::int32_t, kKeyItemCount> remaining_charges_{};
    StageGenerationOutput stage_info_;
    PaddleState paddle_;
    std::array<std::array<FieldTile, kFieldRows>, kFieldCols> grid_{};
    std::vector<Ball> balls_;
    std::vector<Bullet> bullets_;
    std::vector<FallingItem> items_;
    std::vector<EnemyEntity> enemies_;
    EffectList lower_effects_;
    EffectList upper_effects_;

    TrialHud hud_;
    BgScroller bg_;
    MessageLog log_;
    MenuController end_menu_;
    std::optional<MusicTrack> paused_music_;
    TrialRng rng_{0x534D5348U};
    std::uint32_t debug_blink_frame_ = 0;
};

}  // namespace smashset
