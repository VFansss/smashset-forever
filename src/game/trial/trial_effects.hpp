#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/audio_events.hpp"
#include "core/framebuffer.hpp"
#include "game/menu_assets.hpp"
#include "game/trial/gameplay_assets.hpp"
#include "game/trial/trial_types.hpp"

namespace smashset {

void tick_effects(EffectList& effects,
                  TrialRng& rng,
                  std::vector<AudioCommand>* audio_out = nullptr) noexcept;
void remove_effects_by_kind(EffectList& effects, EffectKind kind) noexcept;

void draw_effects(const EffectList& effects,
                  Framebuffer& fb,
                  const GameplayAssets& assets,
                  const MenuAssets& menu_assets) noexcept;

void spawn_star_particle(EffectList& out,
                         EffectKind kind,
                         double x,
                         double y,
                         double vx,
                         double vy,
                         std::int32_t color_row,
                         std::int32_t duration) noexcept;

void spawn_star3_particle(EffectList& out,
                          double x,
                          double y,
                          std::int32_t color_row,
                          double gravity,
                          TrialRng& rng) noexcept;

void spawn_spark_particle(EffectList& out,
                          double x,
                          double y,
                          double vx,
                          double vy,
                          std::int32_t color_row,
                          std::int32_t duration) noexcept;

void spawn_text_effect(EffectList& out,
                       double x,
                       double y,
                       std::string text,
                       std::int32_t font_id,
                       double gravity,
                       TrialRng& rng);

void spawn_clock_effect(EffectList& out, double x, double y, std::int32_t mode) noexcept;
void spawn_cursor_effect(EffectList& out, double x, double y, std::int32_t mode) noexcept;
void spawn_ready_go_effect(EffectList& out) noexcept;
void spawn_ryman_effect(EffectList& out, double x, double y, TrialRng& rng) noexcept;

void spawn_block_break_stars(EffectList& tile_effects,
                             std::int32_t col,
                             std::int32_t row,
                             double block_z,
                             TrialRng& rng) noexcept;

void spawn_marble_hit_stars(EffectList& tile_effects,
                            std::int32_t col,
                            std::int32_t row,
                            double block_z,
                            TrialRng& rng) noexcept;

void spawn_radial_star1_burst(EffectList& out,
                              double screen_x,
                              double screen_y,
                              std::int32_t count,
                              double speed,
                              std::int32_t color_row,
                              std::int32_t duration) noexcept;

void spawn_radial_spark_burst(EffectList& out,
                              double screen_x,
                              double screen_y,
                              std::int32_t count,
                              double speed,
                              std::int32_t color_row,
                              std::int32_t duration) noexcept;

void spawn_life_tile_change_stars(EffectList& tile_effects,
                                  std::int32_t col,
                                  std::int32_t row,
                                  std::int32_t player_id,
                                  bool gained,
                                  TrialRng& rng) noexcept;

}  // namespace smashset
