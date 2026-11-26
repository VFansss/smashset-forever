#include "game/menu_window.hpp"

#include <algorithm>

namespace smashset {

namespace {

constexpr Color32 kColorKeyBlack{0, 0, 0, 255};

}  // namespace

void MenuWindow::set_current(WindowRect rect) noexcept {
    current_ = rect;
}

void MenuWindow::animate_to(WindowRect target) noexcept {
    start_ = current_;
    target_ = target;
    step_ = 0;
    is_open_ = false;
    is_closed_ = false;
}

void MenuWindow::tick() noexcept {
    if (step_ != -1 && duration_ > 0) {
        const std::int32_t next_step = step_ + 1;
        current_.cx = start_.cx + ((target_.cx - start_.cx) * next_step) / duration_;
        current_.cy = start_.cy + ((target_.cy - start_.cy) * next_step) / duration_;
        current_.w = start_.w + ((target_.w - start_.w) * next_step) / duration_;
        current_.h = start_.h + ((target_.h - start_.h) * next_step) / duration_;
        step_ = next_step;
        if (step_ >= duration_) {
            step_ = -1;
            is_open_ = true;
            is_closed_ = false;
        }
    }

    if (current_.w == 0 || current_.h == 0) {
        is_open_ = false;
        is_closed_ = true;
    } else if (current_.w == target_.w && current_.h == target_.h) {
        is_open_ = true;
        is_closed_ = false;
    }
}

void MenuWindow::render(Framebuffer& fb, const MenuAssets& assets) const noexcept {
    if (current_.w <= 0 || current_.h <= 0) {
        return;
    }

    const std::int32_t w = current_.w;
    const std::int32_t h = current_.h;
    const std::int32_t left = current_.cx - w / 2;
    const std::int32_t right = current_.cx + w / 2;
    const std::int32_t top = current_.cy - h / 2;
    const std::int32_t bottom = current_.cy + h / 2;

    if (assets.window_bg.has_value()) {
        const std::int32_t bg_w = w + 12;
        const std::int32_t bg_h = h + 12;
        const std::int32_t strip_h = std::max<std::int32_t>(1, assets.window_bg->height);
        for (std::int32_t y_off = 0; y_off < bg_h; y_off += strip_h) {
            const std::int32_t slice_h = std::min<std::int32_t>(strip_h, bg_h - y_off);
            const std::int32_t slice_w = std::min<std::int32_t>(bg_w, assets.window_bg->width);
            fb.blit_image_color_key(*assets.window_bg,
                                    Rect{0, 0, slice_w, slice_h},
                                    left - 6,
                                    top - 6 + y_off,
                                    kColorKeyBlack);
        }
    }

    if (assets.window_h.has_value()) {
        const Rect h_rect{0, 0, std::min<std::int32_t>(w, assets.window_h->width), 6};
        fb.blit_image_color_key(*assets.window_h, h_rect, left, top - 6, kColorKeyBlack);
        fb.blit_image_color_key(*assets.window_h, h_rect, left, bottom, kColorKeyBlack);
    }

    if (assets.window_v.has_value()) {
        const Rect v_rect{0, 0, 6, std::min<std::int32_t>(h, assets.window_v->height)};
        fb.blit_image_color_key(*assets.window_v, v_rect, left - 6, top, kColorKeyBlack);
        fb.blit_image_color_key(*assets.window_v, v_rect, right, top, kColorKeyBlack);
    }

    if (assets.win_corner.has_value()) {
        fb.blit_image_color_key(
            *assets.win_corner, Rect{0, 0, 6, 6}, left - 6, top - 6, kColorKeyBlack);
        fb.blit_image_color_key(
            *assets.win_corner, Rect{6, 0, 6, 6}, right, top - 6, kColorKeyBlack);
        fb.blit_image_color_key(
            *assets.win_corner, Rect{0, 6, 6, 6}, left - 6, bottom, kColorKeyBlack);
        fb.blit_image_color_key(
            *assets.win_corner, Rect{6, 6, 6, 6}, right, bottom, kColorKeyBlack);
    }
}

}  // namespace smashset
