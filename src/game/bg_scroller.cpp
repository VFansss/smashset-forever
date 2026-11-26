#include "game/bg_scroller.hpp"

#include <array>
#include <cmath>
#include <utility>

namespace smashset {

namespace {

constexpr Color32 kColorKeyBlack{0, 0, 0, 255};

constexpr std::array<std::pair<double, double>, 4> kScrollVelocities{{
    {-0.5, -0.25},
    {-0.5, 0.25},
    {0.5, -0.25},
    {0.5, 0.25},
}};

[[nodiscard]] std::int32_t compute_wrap_offset(double pos,
                                               std::int32_t half_screen,
                                               std::int32_t tile_extent) noexcept {
    if (tile_extent <= 0) {
        return 0;
    }
    const auto rel = static_cast<std::int32_t>(pos) - half_screen;
    if (pos - static_cast<double>(half_screen) >= 0.0) {
        return tile_extent - (rel % tile_extent);
    }
    return (-rel) % tile_extent;
}

void blit_panel_if_present(Framebuffer& fb,
                           const std::optional<BmpImage>& panel,
                           std::int32_t x,
                           std::int32_t y) noexcept {
    if (!panel.has_value()) {
        return;
    }
    fb.blit_image_color_key(
        *panel, Rect{0, 0, panel->width, panel->height}, x, y, kColorKeyBlack);
}

}  // namespace

void BgScroller::reset(const BmpImage* tile, std::uint8_t direction_index) noexcept {
    tile_ = tile;
    pos_x_ = 0.0;
    pos_y_ = 0.0;
    direction_ = static_cast<std::uint8_t>(direction_index % 4U);
    vx_ = kScrollVelocities[direction_].first;
    vy_ = kScrollVelocities[direction_].second;
}

void BgScroller::tick() noexcept {
    pos_x_ += vx_;
    pos_y_ += vy_;
}

void BgScroller::render(Framebuffer& fb,
                        const MenuAssets& assets,
                        bool draw_panel2,
                        bool simple_mode) const noexcept {
    if (simple_mode) {
        return;
    }

    if (tile_ != nullptr && tile_->width > 0 && tile_->height > 0) {
        const std::int32_t tw = tile_->width;
        const std::int32_t th = tile_->height;
        const std::int32_t off_x = compute_wrap_offset(pos_x_, 320, tw);
        const std::int32_t off_y = compute_wrap_offset(pos_y_, 240, th);
        const std::int32_t cols =
            static_cast<std::int32_t>(std::ceil(static_cast<double>(fb.width()) / tw)) + 1;
        const std::int32_t rows =
            static_cast<std::int32_t>(std::ceil(static_cast<double>(fb.height()) / th)) + 1;

        const std::int32_t start_x = -tw + off_x;
        const std::int32_t start_y = -th + off_y;
        const Rect tile_rect{0, 0, tw, th};

        for (std::int32_t col = 0; col < cols; ++col) {
            const std::int32_t dst_x = start_x + col * tw;
            for (std::int32_t row = 0; row < rows; ++row) {
                const std::int32_t dst_y = start_y + row * th;
                fb.blit_image_color_key(*tile_, tile_rect, dst_x, dst_y, kColorKeyBlack);
            }
        }
    }

    blit_panel_if_present(fb, assets.panel1, 168, 0);
    blit_panel_if_present(fb, assets.panel3, 0, 310);
    if (draw_panel2) {
        blit_panel_if_present(fb, assets.panel2, 168, 170);
    }
}

}  // namespace smashset
