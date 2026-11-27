#include "game/trial/trial_session.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace smashset {

namespace {

constexpr Color32 kColorKeyBlack{0, 0, 0, 255};

void blit_color_key(Framebuffer& fb,
                    const BmpImage& img,
                    Rect src_rect,
                    std::int32_t dst_x,
                    std::int32_t dst_y) noexcept {
    fb.blit_image_color_key(img, src_rect, dst_x, dst_y, kColorKeyBlack);
}

void draw_key_item_count(Framebuffer& fb,
                         const BitmapFont& mini_font,
                         std::int32_t icon_x,
                         std::int32_t icon_y,
                         std::int32_t count) noexcept {
    if (!mini_font.valid() || count <= 0) {
        return;
    }
    const std::int32_t clamped = count % 100;
    const std::int32_t num_x = (clamped < 10) ? (icon_x + 28) : (icon_x + 20);
    mini_font.draw_text(fb, num_x, icon_y + 28, std::to_string(clamped), false);
}

void draw_hud_int(Framebuffer& fb,
                  const BitmapFont& font,
                  std::int32_t x,
                  std::int32_t y,
                  std::int32_t value) noexcept {
    if (!font.valid()) {
        return;
    }
    char buf[32]{};
    std::snprintf(buf, sizeof(buf), "%d", value);
    font.draw_text(fb, x, y, buf, false);
}

enum class RenderEntityKind : std::uint8_t {
    Ball,
    Bullet,
    Enemy,
};

struct SortableEntity {
    RenderEntityKind kind = RenderEntityKind::Ball;
    std::size_t index = 0;
    std::int32_t col = 0;
    std::int32_t row = 0;
    std::int32_t sort_key = 0;
};

[[nodiscard]] std::int32_t calc_enemy_bob_y(const EnemyEntity& e) noexcept {
    switch (e.kind) {
        case EnemyKind::BigEye1:
        case EnemyKind::BigEye2:
        case EnemyKind::BigEye3:
        case EnemyKind::BigEye4:
            return static_cast<std::int32_t>(
                std::sin((2.0 * kPi * static_cast<double>(e.timer)) /
                         static_cast<double>(e.period)) *
                    10.0 -
                18.0);
        case EnemyKind::SmallEye:
            return static_cast<std::int32_t>(
                std::sin((2.0 * kPi * static_cast<double>(e.timer)) / 30.0) * 7.0 - 9.0);
        case EnemyKind::UFO1:
        case EnemyKind::UFO2:
            return static_cast<std::int32_t>(
                std::sin((2.0 * kPi * static_cast<double>(e.timer)) / 90.0) * 5.0 - 20.0);
        default:
            return 0;
    }
}

void draw_enemy_shadow(Framebuffer& fb,
                       const GameplayAssets& assets,
                       const EnemyEntity& e) noexcept {
    const std::int32_t sx = world_to_screen_x(e.x, e.y);
    const std::int32_t sy = world_to_screen_y(e.x, e.y);
    const std::int32_t bob_y = calc_enemy_bob_y(e);

    switch (e.kind) {
        case EnemyKind::BigEye1:
        case EnemyKind::BigEye2:
        case EnemyKind::BigEye3:
        case EnemyKind::BigEye4:
            if (assets.shadow_big_eye.has_value()) {
                const std::int32_t frame = std::clamp(std::abs(bob_y / 5), 0, 5);
                blit_color_key(fb, *assets.shadow_big_eye, Rect{0, frame * 64, 64, 64}, sx - 32, sy - 34);
            }
            break;
        case EnemyKind::SmallEye:
            if (assets.shadow_small_eye.has_value()) {
                const std::int32_t frame = std::clamp(std::abs(bob_y / 3), 0, 5);
                blit_color_key(fb, *assets.shadow_small_eye, Rect{0, frame * 32, 32, 32}, sx - 16, sy - 17);
            }
            break;
        case EnemyKind::UFO1:
        case EnemyKind::UFO2:
            if (assets.shadow_ufo.has_value()) {
                const std::int32_t frame = std::clamp(std::abs(bob_y / 7), 0, 3);
                blit_color_key(fb, *assets.shadow_ufo, Rect{0, frame * 120, 120, 120}, sx - 60, sy - 55);
            }
            break;
        default:
            break;
    }
}

void draw_enemy_body(Framebuffer& fb,
                     const GameplayAssets& assets,
                     const EnemyEntity& e,
                     bool ryman4_wait_state) noexcept {
    const std::int32_t sx = world_to_screen_x(e.x, e.y);
    const std::int32_t sy = world_to_screen_y(e.x, e.y);
    const std::int32_t bob_y = calc_enemy_bob_y(e);

    switch (e.kind) {
        case EnemyKind::BigEye1:
        case EnemyKind::BigEye2:
        case EnemyKind::BigEye3:
        case EnemyKind::BigEye4: {
            const auto idx = static_cast<std::size_t>(e.kind);
            if (assets.big_eye[idx].has_value()) {
                const std::int32_t frame = (e.timer / 6) % 16;
                blit_color_key(
                    fb, *assets.big_eye[idx], Rect{0, frame * 64, 64, 64}, sx - 32, sy - 34 + bob_y);
            }
            break;
        }
        case EnemyKind::SmallEye:
            if (assets.small_eye.has_value()) {
                const std::int32_t frame = (e.timer / 4) % 16;
                blit_color_key(
                    fb, *assets.small_eye, Rect{0, frame * 32, 32, 32}, sx - 16, sy - 17 + bob_y);
            }
            break;
        case EnemyKind::Ryman1:
        case EnemyKind::Ryman2:
        case EnemyKind::Ryman3: {
            const auto idx =
                static_cast<std::size_t>(static_cast<int>(e.kind) - static_cast<int>(EnemyKind::Ryman1));
            if (idx < assets.ryman.size() && assets.ryman[idx].has_value()) {
                const std::int32_t frame = (e.timer < 4) ? 2 : ((e.timer < 12) ? 1 : 0);
                blit_color_key(fb, *assets.ryman[idx], Rect{frame * 64, 0, 64, 108}, sx - 32, sy - 80);
            }
            break;
        }
        case EnemyKind::Ryman4:
            if (ryman4_wait_state) {
                if (assets.ryman4_wait.has_value()) {
                    blit_color_key(fb, *assets.ryman4_wait, Rect{0, 0, 100, 100}, sx - 50, sy - 80);
                }
            } else if (assets.ryman4.has_value()) {
                const std::int32_t frame = (e.anim_tick / 5) % 12;
                blit_color_key(fb, *assets.ryman4, Rect{0, frame * 100, 100, 100}, sx - 50, sy - 80);
            }
            break;
        case EnemyKind::UFO1:
        case EnemyKind::UFO2: {
            const std::size_t idx = (e.kind == EnemyKind::UFO1) ? 0U : 1U;
            if (assets.ufo[idx].has_value()) {
                const std::int32_t frame = e.anim_tick % 4;
                blit_color_key(
                    fb, *assets.ufo[idx], Rect{frame * 120, 0, 120, 120}, sx - 60, sy - 55 + bob_y);
            }
            break;
        }
        case EnemyKind::Gray1:
        case EnemyKind::Gray2: {
            const std::size_t idx = (e.kind == EnemyKind::Gray1) ? 0U : 1U;
            if (assets.gray[idx].has_value()) {
                const std::int32_t frame = (e.anim_tick / 7) % 4;
                blit_color_key(fb, *assets.gray[idx], Rect{frame * 36, 0, 36, 72}, sx - 18, sy - 56);
            }
            break;
        }
        case EnemyKind::Goki:
            if (assets.goki.has_value()) {
                const double spd = std::hypot(e.vx, e.vy);
                double theta = 0.0;
                if (spd > 1e-9) {
                    const double c = std::clamp(e.vx / spd, -1.0, 1.0);
                    theta = (e.vy > 0.0) ? std::acos(c) : (2.0 * kPi - std::acos(c));
                }
                const auto deg =
                    (((static_cast<std::int32_t>(theta * 360.0 / (2.0 * kPi)) % 360) + 480) % 360);
                const std::int32_t dir_row = ((deg * 12) / 360) % 12;
                const std::int32_t col_frame = (e.anim_tick / 2) % 2;
                blit_color_key(
                    fb, *assets.goki, Rect{col_frame * 12, dir_row * 12, 12, 12}, sx - 6, sy - 6);
            }
            break;
    }
}

}  // namespace

void TrialSession::render(Framebuffer& fb,
                          const MenuAssets& menu_assets,
                          const GameplayAssets& gameplay_assets,
                          const GameData& game_data,
                          const KeyItemSet& key_items,
                          ITextRenderer* text_renderer,
                          std::optional<std::size_t> highlighted_hotbar_slot) const noexcept {
    fb.clear(Color32{0, 0, 0, 255});

    const bool simple_mode = game_data.is_simple_mode();
    bg_.render(fb, menu_assets, false, simple_mode);
    log_.render(fb, menu_assets.mini_font, text_renderer);

    // Top KeyItem 8-slot hotbar at (330, 16) showing remaining uses per run.
    for (std::size_t slot = 0; slot < kKeyItemSlotCount; ++slot) {
        const std::int32_t gap = (slot >= 4U) ? 15 : 0;
        const std::int32_t slot_x = 330 + gap + static_cast<std::int32_t>(slot) * 36;
        constexpr std::int32_t kSlotY = 16;

        const std::int32_t item_idx = key_items.equipped_slots[slot];
        if (item_idx < 0 || static_cast<std::size_t>(item_idx) >= kKeyItemCount) {
            if (menu_assets.key_item_null_slot.has_value()) {
                blit_color_key(
                    fb, *menu_assets.key_item_null_slot, Rect{0, 0, 36, 36}, slot_x, kSlotY);
            }
        } else {
            const auto u_idx = static_cast<std::size_t>(item_idx);
            const std::int32_t charges = remaining_charges_[u_idx];
            if (charges <= 0) {
                if (menu_assets.key_item_equipped_icons[u_idx].has_value()) {
                    blit_color_key(fb,
                                   *menu_assets.key_item_equipped_icons[u_idx],
                                   Rect{0, 0, 36, 36},
                                   slot_x,
                                   kSlotY);
                }
            } else {
                if (menu_assets.key_item_icons[u_idx].has_value()) {
                    blit_color_key(fb,
                                   *menu_assets.key_item_icons[u_idx],
                                   Rect{0, 0, 36, 36},
                                   slot_x,
                                   kSlotY);
                }
                draw_key_item_count(fb, menu_assets.mini_font, slot_x, kSlotY, charges);
            }
        }
    }
    draw_hotbar_slot_highlight(fb, highlighted_hotbar_slot);

    // HUD: STAGE, SCORE, SPEED (origin 440, 70; FontM1 normal, FontM2 flashing 20f).
    if (gameplay_assets.font_m1.valid()) {
        const BitmapFont& m1 = gameplay_assets.font_m1;
        const BitmapFont& m2 =
            gameplay_assets.font_m2.valid() ? gameplay_assets.font_m2 : gameplay_assets.font_m1;
        m1.draw_text(fb, 440, 70, "STAGE", false);
        draw_hud_int(fb, (hud_.flash_timers[0] > 0) ? m2 : m1, 520, 70, hud_.stage);

        m1.draw_text(fb, 455, 100, "SCORE", false);
        draw_hud_int(fb, (hud_.flash_timers[1] > 0) ? m2 : m1, 535, 100, hud_.score);

        m1.draw_text(fb, 470, 130, "SPEED", false);
        draw_hud_int(fb, (hud_.flash_timers[2] > 0) ? m2 : m1, 550, 130, hud_.speed);
    }

    // 1. Floor tiles (col = 0..20, row = 1..9).
    for (std::int32_t col = 0; col < kFieldCols; ++col) {
        for (std::int32_t row = 1; row < kFieldRows - 1; ++row) {
            const FieldTile& t = grid_[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)];
            const std::int32_t sx = world_to_screen_x(col * 12, row * 12);
            const std::int32_t sy = world_to_screen_y(col * 12, row * 12);

            if (t.floor.is_life_tile) {
                if (t.floor.life_player == 0) {
                    const bool lit = (10 - row) <= paddle_.life;
                    if (lit && gameplay_assets.floor_life_p1_on.has_value()) {
                        const auto frame = static_cast<std::int32_t>((total_ticks_ / 5ULL) % 6ULL);
                        blit_color_key(fb,
                                       *gameplay_assets.floor_life_p1_on,
                                       Rect{frame * 36, 0, 36, 48},
                                       sx - 12,
                                       sy);
                    } else if (!lit && gameplay_assets.floor_life_p1_off.has_value()) {
                        blit_color_key(
                            fb, *gameplay_assets.floor_life_p1_off, Rect{0, 0, 36, 48}, sx - 12, sy);
                    }
                } else if (gameplay_assets.floor_life_p2_off.has_value()) {
                    blit_color_key(
                        fb, *gameplay_assets.floor_life_p2_off, Rect{0, 0, 36, 48}, sx - 12, sy);
                }
            } else {
                if (const BmpImage* fl = gameplay_assets.resolve_floor(t.floor.variant_id);
                    fl != nullptr) {
                    blit_color_key(fb, *fl, Rect{0, 0, 36, 48}, sx - 12, sy);
                }
                if (t.floor.burned && gameplay_assets.burn.has_value()) {
                    blit_color_key(fb, *gameplay_assets.burn, Rect{0, 0, 36, 36}, sx - 12, sy);
                }
            }
        }
    }

    // 2. Lower effects layer.
    draw_effects(lower_effects_, fb, gameplay_assets, menu_assets);

    // 3. P1 diagonal status gauges (0x0040f676, 0x00418c7b).
    for (std::size_t i = 0; i < paddle_.active_gauge_order.size(); ++i) {
        const GaugeKind kind = paddle_.active_gauge_order[i];
        const auto kind_idx = static_cast<std::size_t>(kind);
        const StatusGauge& gauge = paddle_.gauges[kind_idx];
        if (gauge.remaining <= 0 || gauge.max_duration <= 0) {
            continue;
        }
        const std::int32_t world_x = (19 - static_cast<std::int32_t>(i)) * 12;
        const std::int32_t sx = world_to_screen_x(static_cast<double>(world_x), 24.0);
        const std::int32_t sy = world_to_screen_y(static_cast<double>(world_x), 24.0);
        const std::int32_t dst_x = sx - 84;
        const std::int32_t dst_y = sy;

        if (gameplay_assets.gauge_base.has_value()) {
            blit_color_key(fb, *gameplay_assets.gauge_base, Rect{0, 0, 108, 180}, dst_x, dst_y);
        }
        if (const BmpImage* fill = gameplay_assets.resolve_gauge_fill(kind_idx);
            fill != nullptr && gameplay_assets.gauge_clipper.has_value()) {
            const std::int32_t offset = (gauge.remaining * 150) / gauge.max_duration;
            fb.blit_gauge_clipped(*fill, *gameplay_assets.gauge_clipper, dst_x, dst_y, offset);
        }
    }

    // 4. Falling items & KeyItem pickups.
    for (const FallingItem& item : items_) {
        if (!item.alive) {
            continue;
        }
        const BmpImage* icon = nullptr;
        if (item.is_key_item()) {
            const auto k_idx = static_cast<std::size_t>(item.item_id - 15);
            if (k_idx < kKeyItemCount && menu_assets.key_item_icons[k_idx].has_value()) {
                icon = &(*menu_assets.key_item_icons[k_idx]);
            }
        } else if (item.item_id >= 0 && static_cast<std::size_t>(item.item_id) < kFallingItemCount &&
                   gameplay_assets.item_icons[static_cast<std::size_t>(item.item_id)].has_value()) {
            icon = &(*gameplay_assets.item_icons[static_cast<std::size_t>(item.item_id)]);
        }
        if (icon != nullptr) {
            const std::int32_t ix = world_to_screen_x(item.x, item.y) - icon->width / 2;
            const std::int32_t iy = world_to_screen_y(item.x, item.y) - icon->height / 2;
            blit_color_key(fb, *icon, Rect{0, 0, icon->width, icon->height}, ix, iy);
        }
    }

    // 5. Sort moving entities by isometric cell & screen Y depth (0x00414b00).
    std::vector<SortableEntity> sorted;
    sorted.reserve(balls_.size() + bullets_.size() + enemies_.size());
    auto push_sort = [&](RenderEntityKind k, std::size_t idx, double x, double y) {
        const auto c =
            std::clamp<std::int32_t>(static_cast<std::int32_t>(x) / 12, 0, kFieldCols - 1);
        const auto r =
            std::clamp<std::int32_t>(static_cast<std::int32_t>(y) / 12, 0, kFieldRows - 1);
        const std::int32_t key =
            (c * 11 + r) * 1000 + static_cast<std::int32_t>(x + 2.0 * y);
        sorted.push_back(SortableEntity{k, idx, c, r, key});
    };

    for (std::size_t i = 0; i < balls_.size(); ++i) {
        if (balls_[i].alive) {
            push_sort(RenderEntityKind::Ball, i, balls_[i].x, balls_[i].y);
        }
    }
    for (std::size_t i = 0; i < bullets_.size(); ++i) {
        if (bullets_[i].alive) {
            push_sort(RenderEntityKind::Bullet, i, bullets_[i].x, bullets_[i].y);
        }
    }
    for (std::size_t i = 0; i < enemies_.size(); ++i) {
        if (enemies_[i].alive) {
            push_sort(RenderEntityKind::Enemy, i, enemies_[i].x, enemies_[i].y);
        }
    }
    std::stable_sort(sorted.begin(), sorted.end(), [](const SortableEntity& a, const SortableEntity& b) {
        return a.sort_key < b.sort_key;
    });

    // Draw moving entity ground shadows before blocks & bodies (0x00411548).
    for (const SortableEntity& se : sorted) {
        if (se.kind == RenderEntityKind::Enemy) {
            draw_enemy_shadow(fb, gameplay_assets, enemies_[se.index]);
        }
    }

    // Interleaved painter's loop across (col, row).
    std::size_t cursor = 0;
    for (std::int32_t col = 0; col < kFieldCols; ++col) {
        for (std::int32_t row = 0; row < kFieldRows; ++row) {
            while (cursor < sorted.size() && sorted[cursor].col == col &&
                   sorted[cursor].row == row) {
                const SortableEntity& se = sorted[cursor++];
                switch (se.kind) {
                    case RenderEntityKind::Ball: {
                        const Ball& ball = balls_[se.index];
                        const auto& img = (ball.is_big && gameplay_assets.big_ball.has_value())
                                              ? gameplay_assets.big_ball
                                              : gameplay_assets.ball;
                        if (img.has_value()) {
                            const std::int32_t w = img->width;
                            const std::int32_t frame = std::clamp<std::int32_t>(ball.owner, 0, 3);
                            const std::int32_t sx = world_to_screen_x(ball.x, ball.y) - w / 2;
                            const std::int32_t sy = static_cast<std::int32_t>(
                                static_cast<double>(world_to_screen_y(ball.x, ball.y)) -
                                static_cast<double>(w) / 1.2);
                            blit_color_key(fb, *img, Rect{0, frame * w, w, w}, sx, sy);
                        }
                        break;
                    }
                    case RenderEntityKind::Bullet: {
                        const Bullet& bullet = bullets_[se.index];
                        if (gameplay_assets.bullet.has_value()) {
                            const std::int32_t sx = world_to_screen_x(bullet.x, bullet.y) - 4;
                            const std::int32_t sy = world_to_screen_y(bullet.x, bullet.y) - 5;
                            blit_color_key(fb, *gameplay_assets.bullet, Rect{0, 0, 8, 8}, sx, sy);
                        }
                        break;
                    }
                    case RenderEntityKind::Enemy:
                        draw_enemy_body(fb, gameplay_assets, enemies_[se.index], ryman4_wait_state_);
                        break;
                }
            }

            const FieldTile& tile =
                grid_[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)];
            const std::int32_t tile_sx = world_to_screen_x(col * 12, row * 12);
            const std::int32_t tile_sy = world_to_screen_y(col * 12, row * 12);

            for (std::size_t s = 0; s < tile.stack.size(); ++s) {
                const Block& b = tile.stack[s];
                const double base_z = (s > 0U) ? tile.stack[s - 1U].top_z() : 0.0;
                const std::int32_t dst_x = tile_sx - 12;
                std::int32_t dst_y =
                    tile_sy - b.height_units * 12 - static_cast<std::int32_t>(b.z);

                if (b.kind == BlockKind::Marble) {
                    const auto bob = static_cast<std::int32_t>(
                        std::cos((2.0 * kPi * static_cast<double>(b.bob_phase)) / 60.0) * 10.0 + 5.0);
                    if (gameplay_assets.shadow_marble.has_value()) {
                        if (b.z > base_z) {
                            const std::int32_t sh_frame = std::min<std::int32_t>(
                                static_cast<std::int32_t>((b.z - base_z) / 20.0), 3);
                            blit_color_key(fb,
                                           *gameplay_assets.shadow_marble,
                                           Rect{sh_frame * 36, 0, 36, 36},
                                           dst_x,
                                           tile_sy - static_cast<std::int32_t>(base_z));
                        } else {
                            const std::int32_t sh_frame = (bob < 8) ? 0 : 1;
                            blit_color_key(fb,
                                           *gameplay_assets.shadow_marble,
                                           Rect{sh_frame * 36, 0, 36, 36},
                                           dst_x,
                                           tile_sy - static_cast<std::int32_t>(b.z));
                        }
                    }
                    dst_y -= bob;
                    const auto m_idx =
                        static_cast<std::size_t>(std::clamp<std::int32_t>(b.hp_index, 0, 3));
                    if (gameplay_assets.marble[m_idx].has_value()) {
                        const auto& img = *gameplay_assets.marble[m_idx];
                        const std::int32_t frame = b.anim_frame % std::max<std::int32_t>(1, img.width / 36);
                        blit_color_key(fb, img, Rect{frame * 36, 0, 36, img.height}, dst_x, dst_y);
                    }
                    continue;
                }

                // Standard block shadow when airborne above support.
                if (b.z > base_z && gameplay_assets.shadow_block.has_value()) {
                    const std::int32_t sh_frame = std::min<std::int32_t>(
                        static_cast<std::int32_t>((b.z - base_z) / 20.0), 3);
                    blit_color_key(fb,
                                   *gameplay_assets.shadow_block,
                                   Rect{sh_frame * 36, 0, 36, 36},
                                   dst_x,
                                   tile_sy - static_cast<std::int32_t>(base_z));
                }

                switch (b.kind) {
                    case BlockKind::Normal:
                        if (const BmpImage* img = gameplay_assets.resolve_block_normal(b.variant_id);
                            img != nullptr) {
                            const std::int32_t cols = std::max<std::int32_t>(1, img->width / 36);
                            const std::int32_t frame = b.anim_frame % cols;
                            blit_color_key(fb, *img, Rect{frame * 36, 0, 36, img->height}, dst_x, dst_y);
                        }
                        break;
                    case BlockKind::Hard:
                        if (const BmpImage* img = gameplay_assets.resolve_block_hard(b.variant_id);
                            img != nullptr) {
                            const std::int32_t cols = std::max<std::int32_t>(1, img->width / 36);
                            const std::int32_t slice =
                                std::clamp<std::int32_t>(b.hp_index, 0, cols - 1);
                            blit_color_key(fb, *img, Rect{slice * 36, 0, 36, img->height}, dst_x, dst_y);
                        }
                        break;
                    case BlockKind::Bomb:
                        if (gameplay_assets.block_bomb.has_value()) {
                            const auto& img = *gameplay_assets.block_bomb;
                            const std::int32_t frame = b.anim_frame % std::max<std::int32_t>(1, img.width / 36);
                            blit_color_key(fb, img, Rect{frame * 36, 0, 36, img.height}, dst_x, dst_y);
                        }
                        break;
                    case BlockKind::PlusItem:
                        if (gameplay_assets.block_plus_item.has_value()) {
                            const auto& img = *gameplay_assets.block_plus_item;
                            blit_color_key(fb, img, Rect{0, 0, img.width, img.height}, dst_x, dst_y);
                        }
                        break;
                    case BlockKind::MinusItem:
                        if (gameplay_assets.block_minus_item.has_value()) {
                            const auto& img = *gameplay_assets.block_minus_item;
                            blit_color_key(fb, img, Rect{0, 0, img.width, img.height}, dst_x, dst_y);
                        }
                        break;
                    case BlockKind::Goki:
                        if (gameplay_assets.block_goki.has_value()) {
                            const auto& img = *gameplay_assets.block_goki;
                            blit_color_key(fb, img, Rect{0, 0, img.width, img.height}, dst_x, dst_y);
                        }
                        break;
                    case BlockKind::ItemBox:
                        if (gameplay_assets.block_item_box.has_value()) {
                            const auto& img = *gameplay_assets.block_item_box;
                            blit_color_key(fb, img, Rect{0, 0, img.width, img.height}, dst_x, dst_y);
                        }
                        break;
                    case BlockKind::Wall:
                        if (const BmpImage* img = gameplay_assets.resolve_wall(b.variant_id);
                            img != nullptr) {
                            blit_color_key(fb, *img, Rect{0, 0, img->width, img->height}, dst_x, dst_y);
                        }
                        break;
                    case BlockKind::WallRyman:
                        if (const BmpImage* img = gameplay_assets.resolve_wall(b.variant_id);
                            img != nullptr) {
                            blit_color_key(fb, *img, Rect{0, 0, img->width, img->height}, dst_x, dst_y);
                        }
                        if (gameplay_assets.falling_ryman.has_value()) {
                            const std::int32_t frame = (b.ryman_drop_y == 0.0) ? 0 : 1;
                            const std::int32_t ryman_y =
                                dst_y - 22 + static_cast<std::int32_t>(b.ryman_drop_y);
                            blit_color_key(fb,
                                           *gameplay_assets.falling_ryman,
                                           Rect{frame * 36, 0, 36, 100},
                                           tile_sx + 1,
                                           ryman_y);
                        }
                        break;
                    case BlockKind::Slider: {
                        const std::optional<BmpImage>* slider_img = nullptr;
                        if (b.slider_player == 0) {
                            slider_img = (paddle_.is_gauge_active(GaugeKind::Barrier) &&
                                          gameplay_assets.slider_p1_barrier.has_value())
                                             ? &gameplay_assets.slider_p1_barrier
                                             : &gameplay_assets.slider_p1;
                        } else {
                            slider_img = &gameplay_assets.slider_p2;
                        }
                        if (slider_img != nullptr && slider_img->has_value()) {
                            const auto& img = **slider_img;
                            const std::int32_t cols = std::max<std::int32_t>(1, img.width / 36);
                            const std::int32_t delay =
                                (b.slider_player == 0 && paddle_.is_gauge_active(GaugeKind::Barrier)) ? 3 : 5;
                            const auto frame =
                                static_cast<std::int32_t>((total_ticks_ / static_cast<std::uint64_t>(delay)) %
                                                          static_cast<std::uint64_t>(cols));
                            blit_color_key(fb, img, Rect{frame * 36, 0, 36, 48}, dst_x, dst_y);
                        }
                        break;
                    }
                    case BlockKind::Marble:
                        break;
                }
            }

            draw_effects(tile.local_effects, fb, gameplay_assets, menu_assets);
        }
    }

    // 6. P1 Lock overlay, Paddle segments, Pinch, Stop overlay.
    if (paddle_.is_gauge_active(GaugeKind::Lock) && gameplay_assets.lock_p1.has_value()) {
        const std::int32_t lx = world_to_screen_x(paddle_.x + 3.0, paddle_.y) + 5;
        const std::int32_t ly = world_to_screen_y(paddle_.x + 3.0, paddle_.y) - 15;
        blit_color_key(fb, *gameplay_assets.lock_p1, Rect{0, 0, 72, 60}, lx, ly);
    }

    {
        const auto half = static_cast<std::int32_t>(paddle_.half_length());
        const std::int32_t y0 = static_cast<std::int32_t>(paddle_.y) - half;
        if (gameplay_assets.bar_p1_b.has_value()) {
            const std::int32_t sx = world_to_screen_x(paddle_.x, static_cast<double>(y0)) - 12;
            const std::int32_t sy = world_to_screen_y(paddle_.x, static_cast<double>(y0)) - 12;
            blit_color_key(fb, *gameplay_assets.bar_p1_b, Rect{0, 0, 36, 48}, sx, sy);
        }
        if (gameplay_assets.bar_p1_m.has_value()) {
            for (std::int32_t seg = 0; seg < paddle_.segments; ++seg) {
                const auto wy = static_cast<double>(y0 + 4 + seg * 4);
                const std::int32_t sx = world_to_screen_x(paddle_.x, wy) - 12;
                const std::int32_t sy = world_to_screen_y(paddle_.x, wy) - 12;
                blit_color_key(fb, *gameplay_assets.bar_p1_m, Rect{0, 0, 36, 48}, sx, sy);
            }
        }
        if (gameplay_assets.bar_p1_f.has_value()) {
            const auto wy = static_cast<double>(static_cast<std::int32_t>(paddle_.y) + half - 4);
            const std::int32_t sx = world_to_screen_x(paddle_.x, wy) - 12;
            const std::int32_t sy = world_to_screen_y(paddle_.x, wy) - 12;
            blit_color_key(fb, *gameplay_assets.bar_p1_f, Rect{0, 0, 36, 48}, sx, sy);
        }
    }

    if (paddle_.life == 1 && gameplay_assets.pinch.has_value()) {
        constexpr std::array<std::int32_t, 4> kPinchFrames{0, 1, 2, 1};
        const std::int32_t frame = kPinchFrames[static_cast<std::size_t>((paddle_.pinch_anim_tick / 4) % 4)];
        blit_color_key(fb, *gameplay_assets.pinch, Rect{0, frame * 100, 100, 100}, 540, 380);
    }

    if (paddle_.is_gauge_active(GaugeKind::Stop) && gameplay_assets.stop.has_value()) {
        const std::int32_t sx = world_to_screen_x(paddle_.x + 3.0, paddle_.y) - 25;
        const std::int32_t sy = world_to_screen_y(paddle_.x + 3.0, paddle_.y) - 80;
        blit_color_key(fb, *gameplay_assets.stop, Rect{0, 0, 50, 70}, sx, sy);
    }

    // 7. Sight line & reticle (CSight::Draw 0x0042c5b4).
    if (paddle_.sight.visible) {
        const std::int32_t sx0 = world_to_screen_x(paddle_.sight.anchor_x, paddle_.y);
        const std::int32_t sy0 = world_to_screen_y(paddle_.sight.anchor_x, paddle_.y) - 12;
        const auto dx_w = static_cast<std::int32_t>(std::sin(paddle_.sight.angle) * 50.0);
        const auto dy_w = static_cast<std::int32_t>(-std::cos(paddle_.sight.angle) * 50.0);
        const std::int32_t sx1 =
            world_to_screen_x(paddle_.sight.anchor_x + static_cast<double>(dx_w),
                              paddle_.y + static_cast<double>(dy_w));
        const std::int32_t sy1 =
            world_to_screen_y(paddle_.sight.anchor_x + static_cast<double>(dx_w),
                              paddle_.y + static_cast<double>(dy_w)) -
            12;
        fb.draw_line(sx0, sy0, sx1, sy1, Color32{255, 0, 0, 255});
        if (gameplay_assets.sight_p1.has_value()) {
            blit_color_key(fb, *gameplay_assets.sight_p1, Rect{0, 0, 252, 252}, sx0 - 126, sy0 - 126);
        }
    }

    // 8. Blind balloon overlay (0x0040fc0c).
    if (gameplay_assets.blind.has_value()) {
        const std::int32_t bx = world_to_screen_x(paddle_.blind.x, paddle_.blind.y) - 130;
        const std::int32_t by = world_to_screen_y(paddle_.blind.x, paddle_.blind.y) - 130;
        blit_color_key(fb, *gameplay_assets.blind, Rect{0, 0, 260, 260}, bx, by);
    }

    // 9. Endless warning text above stalled balls (0x00436312).
    for (const Ball& ball : balls_) {
        if (!ball.alive || ball.endless_timer < 900 || !menu_assets.menu_fonts[3].valid()) {
            continue;
        }
        const std::int32_t ex = world_to_screen_x(ball.x, ball.y);
        const std::int32_t ey = world_to_screen_y(ball.x, ball.y) - 40;
        const char* label = (ball.endless_timer >= 1020)
                                ? "ENDLESS  1"
                                : ((ball.endless_timer >= 960) ? "ENDLESS  2" : "ENDLESS  3");
        menu_assets.menu_fonts[3].draw_text(fb, ex, ey, label, true);
    }

    // 10. Upper effects layer (ReadyGo, Spark, Clock, Cursor, Text, Star3, Ryman).
    draw_effects(upper_effects_, fb, gameplay_assets, menu_assets);

    // 11. GameClear banner + pause/end RESTART/EXIT menu overlay.
    if (phase_ == TrialPhase::GameClear && gameplay_assets.game_clear.has_value()) {
        const std::int32_t frame = (phase_ticks_ / 8) % 5;
        blit_color_key(
            fb, *gameplay_assets.game_clear, Rect{0, frame * 100, 640, 100}, 0, 50);
    }
    if (phase_ != TrialPhase::Playing) {
        end_menu_.render(fb, menu_assets);
    }
}

}  // namespace smashset
