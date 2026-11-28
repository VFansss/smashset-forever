#include "game/trial/trial_effects.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace smashset {

namespace {

constexpr Color32 kColorKeyBlack{0, 0, 0, 255};

[[nodiscard]] const BitmapFont* select_effect_font(const MenuAssets& menu_assets,
                                                   std::int32_t font_id) noexcept {
    const std::int32_t idx = std::clamp<std::int32_t>(font_id, 1, 4) - 1;
    const BitmapFont& font = menu_assets.menu_fonts[static_cast<std::size_t>(idx)];
    return font.valid() ? &font : nullptr;
}

void draw_sheet_cell(Framebuffer& fb,
                     const BmpImage& img,
                     std::int32_t cell_x,
                     std::int32_t cell_y,
                     std::int32_t cell_w,
                     std::int32_t cell_h,
                     std::int32_t dst_x,
                     std::int32_t dst_y) noexcept {
    fb.blit_image_color_key(img, Rect{cell_x, cell_y, cell_w, cell_h}, dst_x, dst_y, kColorKeyBlack);
}

}  // namespace

void tick_effects(EffectList& effects,
                  TrialRng& rng,
                  std::vector<AudioCommand>* audio_out) noexcept {
    for (std::size_t i = effects.size(); i > 0U; --i) {
        VisualEffect& fx = effects[i - 1U];
        ++fx.tick;
        bool keep = true;

        switch (fx.kind) {
            case EffectKind::Star1:
                fx.x += fx.vx;
                fx.y += fx.vy;
                fx.vx *= 0.93;
                fx.vy *= 0.93;
                keep = fx.tick < fx.duration;
                break;

            case EffectKind::Star2:
            case EffectKind::Spark:
                fx.x += fx.vx;
                fx.y += fx.vy;
                fx.vx *= 0.94;
                fx.vy *= 0.94;
                keep = fx.tick < fx.duration;
                break;

            case EffectKind::Cursor:
                fx.x += fx.vx;
                fx.y += fx.vy;
                fx.vx *= 0.95;
                fx.vy *= 0.95;
                keep = fx.tick < fx.duration;
                break;

            case EffectKind::Star3:
            case EffectKind::Text:
            case EffectKind::Clock:
                fx.x += fx.vx;
                fx.y -= fx.vy;
                fx.vy -= fx.gravity;
                if (fx.kind == EffectKind::Clock) {
                    const bool oob =
                        (fx.gravity >= 0.0 && fx.y >= 600.0) || (fx.gravity <= 0.0 && fx.y <= -120.0);
                    keep = !oob && (fx.tick < fx.duration);
                } else {
                    const bool oob =
                        (fx.gravity >= 0.0 && fx.y >= 580.0) || (fx.gravity <= 0.0 && fx.y <= -100.0);
                    keep = !oob && (fx.tick < fx.duration);
                }
                break;

            case EffectKind::ReadyGo:
                if (audio_out != nullptr) {
                    if (fx.tick == 1 || fx.tick == 60 || fx.tick == 120) {
                        audio_out->push_back(AudioCommand::play_sfx(SfxId::Count));
                    } else if (fx.tick == 180) {
                        audio_out->push_back(AudioCommand::play_sfx(SfxId::Start));
                    }
                }
                keep = fx.tick < fx.duration;
                break;

            case EffectKind::Ryman:
                fx.x += fx.vx;
                fx.y += fx.vy;
                fx.vy += fx.gravity;
                if (fx.x < 16.0 || fx.x >= 624.0) {
                    fx.vx = -fx.vx * 0.9;
                }
                if (fx.y >= 440.0 && fx.vy > 0.0 && !fx.passed_floor) {
                    if (rng.next_int(5) == 0) {
                        fx.passed_floor = true;
                    } else {
                        fx.vy = -fx.vy * 0.85;
                        fx.gravity = 0.3;
                    }
                }
                keep = !(fx.passed_floor && fx.vy > 0.0 && fx.y >= 520.0) && (fx.tick < fx.duration);
                break;
        }

        if (!keep) {
            effects.erase(effects.begin() + static_cast<std::ptrdiff_t>(i - 1U));
        }
    }
}

void remove_effects_by_kind(EffectList& effects, EffectKind kind) noexcept {
    effects.erase(std::remove_if(effects.begin(),
                                 effects.end(),
                                 [kind](const VisualEffect& fx) { return fx.kind == kind; }),
                  effects.end());
}

void draw_effects(const EffectList& effects,
                  Framebuffer& fb,
                  const GameplayAssets& assets,
                  const MenuAssets& menu_assets) noexcept {
    for (std::size_t idx = 0; idx < effects.size(); ++idx) {
        const VisualEffect& fx = effects[idx];
        const auto ix = static_cast<std::int32_t>(fx.x);
        const auto iy = static_cast<std::int32_t>(fx.y);
        const std::int32_t color_row =
            (fx.variant == 8) ? static_cast<std::int32_t>((fx.tick + static_cast<std::int32_t>(idx) * 3) % 7)
                              : std::clamp<std::int32_t>(fx.variant, 0, 7);

        switch (fx.kind) {
            case EffectKind::Star1:
                if (assets.effect_star1.has_value() && fx.duration > 0) {
                    const std::int32_t frame = std::clamp((fx.tick * 6) / fx.duration, 0, 5);
                    draw_sheet_cell(
                        fb, *assets.effect_star1, frame * 24, color_row * 24, 24, 24, ix - 12, iy - 12);
                }
                break;

            case EffectKind::Star2:
                if (assets.effect_star2.has_value() && fx.duration > 0) {
                    const std::int32_t frame = std::clamp((fx.tick * 6) / fx.duration, 0, 5);
                    draw_sheet_cell(
                        fb, *assets.effect_star2, frame * 24, color_row * 24, 24, 24, ix - 12, iy - 12);
                }
                break;

            case EffectKind::Star3:
                if (assets.effect_star3.has_value()) {
                    const std::int32_t frame = (fx.tick / 3) % 4;
                    draw_sheet_cell(
                        fb, *assets.effect_star3, frame * 24, color_row * 24, 24, 24, ix - 12, iy - 12);
                }
                break;

            case EffectKind::Spark:
                if (assets.effect_spark.has_value() && fx.duration > 0) {
                    const std::int32_t frame = std::clamp((fx.tick * 4) / fx.duration, 0, 3);
                    draw_sheet_cell(
                        fb, *assets.effect_spark, frame * 64, color_row * 64, 64, 64, ix - 32, iy - 32);
                }
                break;

            case EffectKind::Text:
                if (const BitmapFont* font = select_effect_font(menu_assets, fx.variant); font != nullptr) {
                    font->draw_text(fb, ix, iy, fx.text, true);
                }
                break;

            case EffectKind::Clock: {
                const auto& sheet = (fx.variant == 1) ? assets.effect_clock1 : assets.effect_clock2;
                if (sheet.has_value()) {
                    const std::int32_t frame = (fx.tick / 4) % 12;
                    draw_sheet_cell(fb, *sheet, 0, frame * 120, 120, 120, ix - 60, iy - 60);
                }
                break;
            }

            case EffectKind::Cursor: {
                const auto& sheet = (fx.variant == 0) ? assets.effect_cursor1 : assets.effect_cursor2;
                if (sheet.has_value()) {
                    const std::int32_t frame = std::clamp(fx.tick / 5, 0, 4);
                    draw_sheet_cell(fb, *sheet, frame * 36, 0, 36, 36, ix - 18, iy - 18);
                }
                break;
            }

            case EffectKind::ReadyGo: {
                if (assets.effect_ready_go.has_value()) {
                    std::int32_t row = 0;
                    if (fx.tick >= 180) {
                        row = 3;
                    } else if (fx.tick >= 120) {
                        row = 2;
                    } else if (fx.tick >= 60) {
                        row = 1;
                    }
                    draw_sheet_cell(
                        fb, *assets.effect_ready_go, 0, row * 96, 288, 96, ix - 144, iy - 48);
                }
                break;
            }

            case EffectKind::Ryman:
                if (assets.effect_ryman.has_value()) {
                    const std::int32_t frame = (fx.tick / 8) % 8;
                    draw_sheet_cell(
                        fb, *assets.effect_ryman, 0, frame * 80, 32, 80, ix - 16, iy - 40);
                }
                break;
        }
    }
}

void spawn_star_particle(EffectList& out,
                         EffectKind kind,
                         double x,
                         double y,
                         double vx,
                         double vy,
                         std::int32_t color_row,
                         std::int32_t duration) noexcept {
    VisualEffect fx;
    fx.kind = kind;
    fx.x = x;
    fx.y = y;
    fx.vx = vx;
    fx.vy = vy;
    fx.tick = 0;
    fx.duration = duration;
    fx.variant = color_row;
    out.push_back(std::move(fx));
}

void spawn_star3_particle(EffectList& out,
                          double x,
                          double y,
                          std::int32_t color_row,
                          double gravity,
                          TrialRng& rng) noexcept {
    VisualEffect fx;
    fx.kind = EffectKind::Star3;
    fx.x = x;
    fx.y = y;
    fx.vx = static_cast<double>(rng.next_sym(18)) / 10.0;
    fx.vy = static_cast<double>(rng.next_int(50) + 5) / 10.0;
    fx.gravity = gravity;
    fx.duration = kTrialEndlessTargetStages;
    fx.variant = color_row;
    out.push_back(std::move(fx));
}

void spawn_spark_particle(EffectList& out,
                          double x,
                          double y,
                          double vx,
                          double vy,
                          std::int32_t color_row,
                          std::int32_t duration) noexcept {
    VisualEffect fx;
    fx.kind = EffectKind::Spark;
    fx.x = x;
    fx.y = y;
    fx.vx = vx;
    fx.vy = vy;
    fx.duration = duration;
    fx.variant = color_row;
    out.push_back(std::move(fx));
}

void spawn_text_effect(EffectList& out,
                       double x,
                       double y,
                       std::string text,
                       std::int32_t font_id,
                       double gravity,
                       TrialRng& rng) {
    VisualEffect fx;
    fx.kind = EffectKind::Text;
    fx.x = x;
    fx.y = y;
    const auto span = static_cast<std::int32_t>(std::abs(x - 320.0) / 64.0) + 1;
    const double vx_mag = static_cast<double>(rng.next_int(span) + 8) / 10.0;
    fx.vx = (x >= 320.0) ? -vx_mag : vx_mag;
    const std::int32_t y_span = static_cast<std::int32_t>(std::abs(y)) / 10 + 1;
    fx.vy = static_cast<double>(rng.next_int(y_span) + 5) / 10.0;
    fx.gravity = gravity;
    fx.duration = kTrialEndlessTargetStages;
    fx.variant = font_id;
    fx.text = std::move(text);
    out.push_back(std::move(fx));
}

void spawn_clock_effect(EffectList& out, double x, double y, std::int32_t mode) noexcept {
    VisualEffect fx;
    fx.kind = EffectKind::Clock;
    fx.x = x;
    fx.y = y;
    fx.vx = 0.0;
    if (mode == 1) {
        fx.vy = -2.0;
        fx.gravity = -0.15;
    } else {
        fx.vy = 2.0;
        fx.gravity = 0.15;
    }
    fx.duration = 10000;
    fx.variant = mode;
    out.push_back(std::move(fx));
}

void spawn_cursor_effect(EffectList& out, double x, double y, std::int32_t mode) noexcept {
    VisualEffect fx;
    fx.kind = EffectKind::Cursor;
    fx.x = x;
    fx.y = y;
    if (mode == 0) {
        fx.vx = 1.5;
        fx.vy = -3.0;
    } else {
        fx.vx = -1.5;
        fx.vy = 3.0;
    }
    fx.duration = 24;
    fx.variant = mode;
    out.push_back(std::move(fx));
}

void spawn_ready_go_effect(EffectList& out) noexcept {
    VisualEffect fx;
    fx.kind = EffectKind::ReadyGo;
    fx.x = 320.0;
    fx.y = 240.0;
    fx.duration = 200;
    out.push_back(std::move(fx));
}

void spawn_ryman_effect(EffectList& out, double x, double y, TrialRng& rng) noexcept {
    VisualEffect fx;
    fx.kind = EffectKind::Ryman;
    fx.x = x;
    fx.y = y;
    fx.vx = static_cast<double>(rng.next_sym(18)) / 10.0;
    fx.vy = -static_cast<double>(rng.next_int(50) + 5) / 10.0;
    fx.gravity = 0.08;
    fx.duration = kTrialEndlessTargetStages;
    out.push_back(std::move(fx));
}

void spawn_block_break_stars(EffectList& tile_effects,
                             std::int32_t col,
                             std::int32_t row,
                             double block_z,
                             TrialRng& rng) noexcept {
    const double cx = static_cast<double>(world_to_screen_x(col * 12.0 + 6.0, row * 12.0 + 6.0));
    const double cy =
        static_cast<double>(world_to_screen_y(col * 12.0 + 6.0, row * 12.0 + 6.0)) - block_z;
    for (std::int32_t i = 0; i < 10; ++i) {
        const auto speed = static_cast<double>(rng.next_int(15) + 5);
        const double angle = (kPi / 8.0) - (static_cast<double>(i) * kPi / 3.0) / 10.0;
        const std::int32_t dur = rng.next_int(10) + 20;
        spawn_star_particle(tile_effects,
                            EffectKind::Star2,
                            cx,
                            cy,
                            std::cos(angle) * speed,
                            -std::sin(angle) * speed,
                            8,
                            dur);
    }
}

void spawn_marble_hit_stars(EffectList& tile_effects,
                            std::int32_t col,
                            std::int32_t row,
                            double block_z,
                            TrialRng& rng) noexcept {
    const double cx = static_cast<double>(world_to_screen_x(col * 12.0 + 6.0, row * 12.0 + 6.0));
    const double cy =
        static_cast<double>(world_to_screen_y(col * 12.0 + 6.0, row * 12.0 + 6.0)) - block_z;
    for (std::int32_t i = 0; i < 15; ++i) {
        const auto speed = static_cast<double>(rng.next_int(15) + 5);
        const double angle = (kPi / 8.0) - (static_cast<double>(i) * kPi / 3.0) / 15.0;
        const std::int32_t dur = rng.next_int(10) + 30;
        spawn_star_particle(tile_effects,
                            EffectKind::Star1,
                            cx,
                            cy,
                            std::cos(angle) * speed,
                            -std::sin(angle) * speed,
                            8,
                            dur);
    }
}

void spawn_radial_star1_burst(EffectList& out,
                              double screen_x,
                              double screen_y,
                              std::int32_t count,
                              double speed,
                              std::int32_t color_row,
                              std::int32_t duration) noexcept {
    if (count <= 0) {
        return;
    }
    for (std::int32_t i = 0; i < count; ++i) {
        const double angle = (2.0 * kPi * static_cast<double>(i)) / static_cast<double>(count);
        spawn_star_particle(out,
                            EffectKind::Star1,
                            screen_x,
                            screen_y,
                            std::cos(angle) * speed,
                            -std::sin(angle) * speed,
                            color_row,
                            duration);
    }
}

void spawn_radial_spark_burst(EffectList& out,
                              double screen_x,
                              double screen_y,
                              std::int32_t count,
                              double speed,
                              std::int32_t color_row,
                              std::int32_t duration) noexcept {
    if (count <= 0) {
        return;
    }
    for (std::int32_t i = 0; i < count; ++i) {
        const double angle = (2.0 * kPi * static_cast<double>(i)) / static_cast<double>(count);
        spawn_spark_particle(out,
                             screen_x,
                             screen_y,
                             std::cos(angle) * speed,
                             -std::sin(angle) * speed,
                             color_row,
                             duration);
    }
}

void spawn_life_tile_change_stars(EffectList& tile_effects,
                                  std::int32_t col,
                                  std::int32_t row,
                                  std::int32_t player_id,
                                  bool gained,
                                  TrialRng& rng) noexcept {
    const std::int32_t color = (player_id == 0) ? 3 : 5;
    if (gained) {
        const double sx = static_cast<double>(world_to_screen_x(col * 12.0 + 6.0, row * 12.0 + 6.0));
        const double sy = static_cast<double>(world_to_screen_y(col * 12.0 + 6.0, row * 12.0 + 6.0));
        spawn_radial_star1_burst(tile_effects, sx, sy, 20, 6.0, color, 20);
        return;
    }

    for (std::int32_t i = 0; i < 20; ++i) {
        const double wx = col * 12.0 + static_cast<double>(rng.next_int(12));
        const double wy = row * 12.0 + static_cast<double>(rng.next_int(12));
        const double s = static_cast<double>(rng.next_int(80)) / 10.0;
        const double vx = (player_id == 0) ? s : -s;
        const double vy = (player_id == 0) ? (s * 0.5) : (-s * 0.5);
        spawn_star_particle(tile_effects,
                            EffectKind::Star1,
                            static_cast<double>(world_to_screen_x(wx, wy)),
                            static_cast<double>(world_to_screen_y(wx, wy)),
                            vx,
                            vy,
                            color,
                            30);
    }
}

}  // namespace smashset
