#include "game/vs/vs_session.hpp"

#include <algorithm>
#include <array>
#include <cmath>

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

enum class VsRenderEntityKind : std::uint8_t {
    Ball,
    Bullet,
};

struct VsSortableEntity {
    VsRenderEntityKind kind = VsRenderEntityKind::Ball;
    std::size_t index = 0;
    std::int32_t col = 0;
    std::int32_t row = 0;
    std::int32_t sort_key = 0;
};

void draw_player_gauges(Framebuffer& fb,
                        const GameplayAssets& assets,
                        std::int32_t player_id,
                        const PaddleState& p) noexcept {
    for (std::size_t i = 0; i < p.active_gauge_order.size(); ++i) {
        const GaugeKind kind = p.active_gauge_order[i];
        const auto kind_idx = static_cast<std::size_t>(kind);
        const StatusGauge& gauge = p.gauges[kind_idx];
        if (gauge.remaining <= 0 || gauge.max_duration <= 0) {
            continue;
        }
        const std::int32_t world_x = (player_id == 0)
                                         ? (19 - static_cast<std::int32_t>(i)) * 12
                                         : (static_cast<std::int32_t>(i) + 1) * 12;
        const std::int32_t dst_x =
            world_to_screen_x(static_cast<double>(world_x), 24.0) - 84;
        const std::int32_t dst_y =
            world_to_screen_y(static_cast<double>(world_x), 24.0);

        if (assets.gauge_base.has_value()) {
            blit_color_key(fb, *assets.gauge_base, Rect{0, 0, 108, 180}, dst_x, dst_y);
        }
        if (const BmpImage* fill = assets.resolve_gauge_fill(kind_idx);
            fill != nullptr && assets.gauge_clipper.has_value()) {
            const std::int32_t offset = (gauge.remaining * 150) / gauge.max_duration;
            fb.blit_gauge_clipped(*fill, *assets.gauge_clipper, dst_x, dst_y, offset);
        }
    }
}

void draw_player_bar(Framebuffer& fb,
                     const GameplayAssets& assets,
                     std::int32_t player_id,
                     const PaddleState& p) noexcept {
    const double center_x = (player_id == 0) ? (p.x + 3.0) : (p.x + 9.0);

    if (p.is_gauge_active(GaugeKind::Lock)) {
        const auto& lock_img = (player_id == 0) ? assets.lock_p1 : assets.lock_p2;
        if (lock_img.has_value()) {
            const std::int32_t lx =
                world_to_screen_x(center_x, p.y) + ((player_id == 0) ? 5 : -77);
            const std::int32_t ly =
                world_to_screen_y(center_x, p.y) + ((player_id == 0) ? -15 : -58);
            blit_color_key(fb, *lock_img, Rect{0, 0, 72, 60}, lx, ly);
        }
    }

    const auto& bar_b = (player_id == 0) ? assets.bar_p1_b : assets.bar_p2_b;
    const auto& bar_m = (player_id == 0) ? assets.bar_p1_m : assets.bar_p2_m;
    const auto& bar_f = (player_id == 0) ? assets.bar_p1_f : assets.bar_p2_f;

    const auto half = static_cast<std::int32_t>(p.half_length());
    const std::int32_t y0 = static_cast<std::int32_t>(p.y) - half;
    if (bar_b.has_value()) {
        const std::int32_t sx = world_to_screen_x(p.x, static_cast<double>(y0)) - 12;
        const std::int32_t sy = world_to_screen_y(p.x, static_cast<double>(y0)) - 12;
        blit_color_key(fb, *bar_b, Rect{0, 0, 36, 48}, sx, sy);
    }
    if (bar_m.has_value()) {
        for (std::int32_t seg = 0; seg < p.segments; ++seg) {
            const auto wy = static_cast<double>(y0 + 4 + seg * 4);
            const std::int32_t sx = world_to_screen_x(p.x, wy) - 12;
            const std::int32_t sy = world_to_screen_y(p.x, wy) - 12;
            blit_color_key(fb, *bar_m, Rect{0, 0, 36, 48}, sx, sy);
        }
    }
    if (bar_f.has_value()) {
        const auto wy = static_cast<double>(static_cast<std::int32_t>(p.y) + half - 4);
        const std::int32_t sx = world_to_screen_x(p.x, wy) - 12;
        const std::int32_t sy = world_to_screen_y(p.x, wy) - 12;
        blit_color_key(fb, *bar_f, Rect{0, 0, 36, 48}, sx, sy);
    }

    if (p.life == 1 && assets.pinch.has_value()) {
        constexpr std::array<std::int32_t, 4> kPinchFrames{0, 1, 2, 1};
        const std::int32_t frame =
            kPinchFrames[static_cast<std::size_t>((p.pinch_anim_tick / 4) % 4)];
        const std::int32_t px = (player_id == 0) ? 540 : 0;
        const std::int32_t py = (player_id == 0) ? 380 : 0;
        blit_color_key(fb, *assets.pinch, Rect{0, frame * 100, 100, 100}, px, py);
    }

    if (p.is_gauge_active(GaugeKind::Stop) && assets.stop.has_value()) {
        const std::int32_t sx = world_to_screen_x(center_x, p.y) - 25;
        const std::int32_t sy = world_to_screen_y(center_x, p.y) - 80;
        blit_color_key(fb, *assets.stop, Rect{0, 0, 50, 70}, sx, sy);
    }
}

void draw_player_sight(Framebuffer& fb,
                       const GameplayAssets& assets,
                       std::int32_t player_id,
                       const PaddleState& p,
                       VsRule rule) noexcept {
    if (!p.sight.visible || rule == VsRule::Survival) {
        return;
    }
    const std::int32_t sx0 = world_to_screen_x(p.sight.anchor_x, p.y);
    const std::int32_t sy0 = world_to_screen_y(p.sight.anchor_x, p.y) - 12;
    const auto dx_w = static_cast<std::int32_t>(std::sin(p.sight.angle) * 50.0);
    const auto dy_w = static_cast<std::int32_t>(-std::cos(p.sight.angle) * 50.0);
    const std::int32_t sx1 =
        world_to_screen_x(p.sight.anchor_x + static_cast<double>(dx_w),
                          p.y + static_cast<double>(dy_w));
    const std::int32_t sy1 =
        world_to_screen_y(p.sight.anchor_x + static_cast<double>(dx_w),
                          p.y + static_cast<double>(dy_w)) -
        12;
    fb.draw_line(sx0, sy0, sx1, sy1, Color32{255, 0, 0, 255});

    const auto& reticle = (player_id == 0) ? assets.sight_p1 : assets.sight_p2;
    if (reticle.has_value()) {
        blit_color_key(fb, *reticle, Rect{0, 0, 252, 252}, sx0 - 126, sy0 - 126);
    }
}

}  // namespace

void VsSession::render(Framebuffer& fb,
                       const MenuAssets& menu_assets,
                       const GameplayAssets& gameplay_assets,
                       const GameData& game_data,
                       std::int32_t p1_wins,
                       std::int32_t p2_wins,
                       ITextRenderer* text_renderer) const noexcept {
    fb.clear(Color32{0, 0, 0, 255});

    const bool simple_mode = game_data.is_simple_mode();
    bg_.render(fb, menu_assets, false, simple_mode);
    log_.render(fb, menu_assets.mini_font, text_renderer);

    const BitmapFont& hud_font =
        gameplay_assets.font_m1.valid() ? gameplay_assets.font_m1 : menu_assets.font_m1;
    draw_vs_hud(fb, hud_font, rule_, p1_wins, p2_wins, has_cpu());

    // 1. Floor tiles & life tiles (col = 0..20, row = 1..9).
    for (std::int32_t col = 0; col < kFieldCols; ++col) {
        for (std::int32_t row = 1; row < kFieldRows - 1; ++row) {
            const FieldTile& t =
                grid_[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)];
            const std::int32_t sx = world_to_screen_x(col * 12, row * 12);
            const std::int32_t sy = world_to_screen_y(col * 12, row * 12);

            if (t.floor.is_life_tile) {
                const bool is_p1 = (t.floor.life_player == 0);
                const std::int32_t life = is_p1 ? p1_.life : p2_.life;
                const bool lit = (10 - row) <= life;
                const auto& on_img = is_p1 ? gameplay_assets.floor_life_p1_on
                                           : gameplay_assets.floor_life_p2_on;
                const auto& off_img = is_p1 ? gameplay_assets.floor_life_p1_off
                                            : gameplay_assets.floor_life_p2_off;
                if (lit && on_img.has_value()) {
                    const auto frame =
                        static_cast<std::int32_t>((total_ticks_ / 5ULL) % 6ULL);
                    blit_color_key(fb, *on_img, Rect{frame * 36, 0, 36, 48}, sx - 12, sy);
                } else if (off_img.has_value()) {
                    blit_color_key(fb, *off_img, Rect{0, 0, 36, 48}, sx - 12, sy);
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

    // 3. P1 & P2 status gauges.
    draw_player_gauges(fb, gameplay_assets, 0, p1_);
    draw_player_gauges(fb, gameplay_assets, 1, p2_);

    // 4. Falling items.
    for (const FallingItem& item : items_) {
        if (!item.alive) {
            continue;
        }
        if (item.item_id >= 0 && static_cast<std::size_t>(item.item_id) < kFallingItemCount &&
            gameplay_assets.item_icons[static_cast<std::size_t>(item.item_id)].has_value()) {
            const BmpImage& icon =
                *gameplay_assets.item_icons[static_cast<std::size_t>(item.item_id)];
            const std::int32_t ix = world_to_screen_x(item.x, item.y) - icon.width / 2;
            const std::int32_t iy = world_to_screen_y(item.x, item.y) - icon.height / 2;
            blit_color_key(fb, icon, Rect{0, 0, icon.width, icon.height}, ix, iy);
        }
    }

    // 5. Sort moving entities by isometric cell & screen Y depth (0x00414ad0).
    std::vector<VsSortableEntity> sorted;
    sorted.reserve(balls_.size() + bullets_.size());
    auto push_sort = [&](VsRenderEntityKind k, std::size_t idx, double x, double y) {
        const auto c =
            std::clamp<std::int32_t>(static_cast<std::int32_t>(x) / 12, 0, kFieldCols - 1);
        const auto r =
            std::clamp<std::int32_t>(static_cast<std::int32_t>(y) / 12, 0, kFieldRows - 1);
        const std::int32_t key =
            (c * 11 + r) * 1000 + static_cast<std::int32_t>(x + 2.0 * y);
        sorted.push_back(VsSortableEntity{k, idx, c, r, key});
    };

    for (std::size_t i = 0; i < balls_.size(); ++i) {
        if (balls_[i].alive) {
            push_sort(VsRenderEntityKind::Ball, i, balls_[i].x, balls_[i].y);
        }
    }
    for (std::size_t i = 0; i < bullets_.size(); ++i) {
        if (bullets_[i].alive) {
            push_sort(VsRenderEntityKind::Bullet, i, bullets_[i].x, bullets_[i].y);
        }
    }
    std::stable_sort(sorted.begin(),
                     sorted.end(),
                     [](const VsSortableEntity& a, const VsSortableEntity& b) {
                         return a.sort_key < b.sort_key;
                     });

    // 6. Depth-sorted grid columns (draw P2 Bar right after col == 0, matching 0x00412e27).
    std::size_t cursor = 0;
    for (std::int32_t col = 0; col < kFieldCols; ++col) {
        for (std::int32_t row = 0; row < kFieldRows; ++row) {
            while (cursor < sorted.size() && sorted[cursor].col == col &&
                   sorted[cursor].row == row) {
                const VsSortableEntity& se = sorted[cursor++];
                if (se.kind == VsRenderEntityKind::Ball) {
                    const Ball& ball = balls_[se.index];
                    if (gameplay_assets.ball.has_value()) {
                        const auto& img = *gameplay_assets.ball;
                        const std::int32_t w = img.width;
                        const std::int32_t frame = std::clamp<std::int32_t>(ball.owner, 0, 3);
                        const std::int32_t sx = world_to_screen_x(ball.x, ball.y) - w / 2;
                        const std::int32_t sy = static_cast<std::int32_t>(
                            static_cast<double>(world_to_screen_y(ball.x, ball.y)) -
                            static_cast<double>(w) / 1.2);
                        blit_color_key(fb, img, Rect{0, frame * w, w, w}, sx, sy);
                    }
                } else {
                    const Bullet& bullet = bullets_[se.index];
                    if (gameplay_assets.bullet.has_value()) {
                        const std::int32_t sx = world_to_screen_x(bullet.x, bullet.y) - 4;
                        const std::int32_t sy = world_to_screen_y(bullet.x, bullet.y) - 5;
                        blit_color_key(fb, *gameplay_assets.bullet, Rect{0, 0, 8, 8}, sx, sy);
                    }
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
                const std::int32_t dst_y =
                    tile_sy - b.height_units * 12 - static_cast<std::int32_t>(b.z);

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
                        const bool is_p1 = (b.slider_player == 0);
                        const bool barrier =
                            is_p1 ? p1_.is_gauge_active(GaugeKind::Barrier)
                                  : p2_.is_gauge_active(GaugeKind::Barrier);
                        const std::optional<BmpImage>* slider_img = nullptr;
                        if (is_p1) {
                            slider_img = (barrier && gameplay_assets.slider_p1_barrier.has_value())
                                             ? &gameplay_assets.slider_p1_barrier
                                             : &gameplay_assets.slider_p1;
                        } else {
                            slider_img = (barrier && gameplay_assets.slider_p2_barrier.has_value())
                                             ? &gameplay_assets.slider_p2_barrier
                                             : &gameplay_assets.slider_p2;
                        }
                        if (slider_img != nullptr && slider_img->has_value()) {
                            const auto& img = **slider_img;
                            const std::int32_t cols = std::max<std::int32_t>(1, img.width / 36);
                            const std::int32_t delay = barrier ? 3 : 5;
                            const auto frame = static_cast<std::int32_t>(
                                (total_ticks_ / static_cast<std::uint64_t>(delay)) %
                                static_cast<std::uint64_t>(cols));
                            blit_color_key(fb, img, Rect{frame * 36, 0, 36, 48}, dst_x, dst_y);
                        }
                        break;
                    }
                    default:
                        break;
                }
            }

            draw_effects(tile.local_effects, fb, gameplay_assets, menu_assets);
        }

        if (col == 0) {
            draw_player_bar(fb, gameplay_assets, 1, p2_);
        }
    }

    // 7. P2 sight, P1 bar, P1 sight, P1 & P2 blind overlays.
    draw_player_sight(fb, gameplay_assets, 1, p2_, rule_);
    draw_player_bar(fb, gameplay_assets, 0, p1_);
    draw_player_sight(fb, gameplay_assets, 0, p1_, rule_);

    if (gameplay_assets.blind.has_value()) {
        const std::int32_t b1x = world_to_screen_x(p1_.blind.x, p1_.blind.y) - 130;
        const std::int32_t b1y = world_to_screen_y(p1_.blind.x, p1_.blind.y) - 130;
        blit_color_key(fb, *gameplay_assets.blind, Rect{0, 0, 260, 260}, b1x, b1y);

        const std::int32_t b2x = world_to_screen_x(p2_.blind.x, p2_.blind.y) - 130;
        const std::int32_t b2y = world_to_screen_y(p2_.blind.x, p2_.blind.y) - 130;
        blit_color_key(fb, *gameplay_assets.blind, Rect{0, 0, 260, 260}, b2x, b2y);
    }

    // 8. Endless warning text above stalled balls.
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

    // 9. Upper effects layer.
    draw_effects(upper_effects_, fb, gameplay_assets, menu_assets);

    // 10. Bouncing win/draw banner (0x00406f78) and end/pause menu.
    if (phase_ == VsPhase::P1Win || phase_ == VsPhase::P2Win || phase_ == VsPhase::Draw) {
        const double t = static_cast<double>(anim_tick_ % 30);
        const auto dy = static_cast<std::int32_t>(3.0 * t - 0.1 * t * t);
        std::size_t font_idx = 0;
        std::string_view banner_text = "1P WIN";
        if (phase_ == VsPhase::P2Win) {
            font_idx = 1;
            banner_text = has_cpu() ? "CPU WIN" : "2P WIN";
        } else if (phase_ == VsPhase::Draw) {
            font_idx = 2;
            banner_text = "DRAW";
        }
        if (menu_assets.menu_fonts[font_idx].valid()) {
            menu_assets.menu_fonts[font_idx].draw_text(fb, 320, 170 - dy, banner_text, true);
        }
    }

    if (phase_ != VsPhase::Playing) {
        end_menu_.render(fb, menu_assets);
    }
}

}  // namespace smashset
