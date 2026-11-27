#include "game/menu_controller.hpp"

#include <algorithm>
#include <utility>

namespace smashset {

void MenuController::configure(std::int32_t center_x,
                               std::int32_t center_y,
                               WindowRect restored_window,
                               std::vector<MenuItem> items,
                               std::size_t initial_cursor,
                               bool cancel_focuses_last) {
    center_x_ = center_x;
    center_y_ = center_y;
    items_ = std::move(items);
    cursor_ = items_.empty() ? 0U : std::min(initial_cursor, items_.size() - 1U);
    repeat_timer_ = 0;
    cancel_focuses_last_ = cancel_focuses_last;

    // Auto-size matching CMenuSuper::RecalcSize (0x00448e13): w = max_len*24 + 20, h = 10 + N*34.
    width_ = 0;
    for (const auto& item : items_) {
        const auto item_w = static_cast<std::int32_t>(item.label.size()) * kGlyphWidth + 2 * kPadding;
        width_ = std::max(width_, item_w);
    }
    height_ = kPadding +
              static_cast<std::int32_t>(items_.size()) * (kGlyphHeight + kPadding);

    window_.set_current(restored_window);
    window_.animate_to(WindowRect{center_x_, center_y_, width_, height_});
}

void MenuController::close_from(WindowRect restored_window,
                                std::int32_t center_x,
                                std::int32_t center_y) {
    center_x_ = center_x;
    center_y_ = center_y;
    items_.clear();
    width_ = 0;
    height_ = 0;
    cursor_ = 0;
    repeat_timer_ = 0;
    cancel_focuses_last_ = false;
    window_.set_current(restored_window);
    window_.animate_to(WindowRect{center_x_, center_y_, 0, 0});
}

void MenuController::move_cursor(std::ptrdiff_t delta, std::vector<AudioCommand>& audio_out) {
    if (items_.empty()) {
        return;
    }
    const auto count = static_cast<std::ptrdiff_t>(items_.size());
    const std::ptrdiff_t wrapped = ((static_cast<std::ptrdiff_t>(cursor_) + delta) % count + count) % count;
    cursor_ = static_cast<std::size_t>(wrapped);
    audio_out.push_back(AudioCommand::play_sfx(SfxId::Select));
}

MenuUpdateResult MenuController::tick(const KeyStateTracker& keys,
                                      const KeyConfig& config,
                                      std::vector<AudioCommand>& audio_out) {
    MenuUpdateResult result;
    window_.tick();

    if (!window_.is_open() || items_.empty()) {
        return result;
    }

    const auto prev_cursor = cursor_;
    const bool up_just = keys.just_pressed(config.p1.up) || keys.just_pressed(config.p2.up);
    const bool down_just = keys.just_pressed(config.p1.down) || keys.just_pressed(config.p2.down);
    const bool up_held =
        keys.phase(config.p1.up) == KeyPhase::Held || keys.phase(config.p2.up) == KeyPhase::Held;
    const bool down_held = keys.phase(config.p1.down) == KeyPhase::Held ||
                           keys.phase(config.p2.down) == KeyPhase::Held;

    if (up_just) {
        move_cursor(-1, audio_out);
    }
    if (down_just) {
        move_cursor(1, audio_out);
    }

    // Repeat after 18 held frames matching 0x00443c80.
    if (up_held && repeat_timer_ > kRepeatDelayFrames) {
        move_cursor(-1, audio_out);
    }
    if (down_held && repeat_timer_ > kRepeatDelayFrames) {
        move_cursor(1, audio_out);
    }

    const bool any_dir_held =
        up_held || down_held || keys.phase(config.p1.left) == KeyPhase::Held ||
        keys.phase(config.p1.right) == KeyPhase::Held ||
        keys.phase(config.p2.left) == KeyPhase::Held ||
        keys.phase(config.p2.right) == KeyPhase::Held;

    if (any_dir_held) {
        if (repeat_timer_ <= kRepeatDelayFrames) {
            ++repeat_timer_;
        } else {
            repeat_timer_ -= kRepeatIntervalStep;
        }
    } else {
        repeat_timer_ = 0;
    }

    result.cursor_changed = (cursor_ != prev_cursor);

    const bool confirm_pressed = keys.just_pressed(config.p1.action[0]) ||
                                 keys.just_pressed(config.p2.action[0]) ||
                                 keys.just_pressed(dik::kReturn);
    if (confirm_pressed) {
        if (items_[cursor_].locked) {
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Baw));
            result.locked_rejected = true;
        } else {
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat1));
            result.confirmed_index = cursor_;
        }
        return result;
    }

    if (keys.just_pressed(dik::kEscape)) {
        result.cancelled = true;
        if (cancel_focuses_last_) {
            const std::size_t last_index = items_.size() - 1U;
            if (cursor_ != last_index) {
                cursor_ = last_index;
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Select));
                result.cursor_changed = (cursor_ != prev_cursor);
            }
        } else {
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat2));
            result.confirmed_index = items_.size() - 1U;
        }
    }

    return result;
}

void MenuController::render(Framebuffer& fb, const MenuAssets& assets) const noexcept {
    window_.render(fb, assets);

    if (!window_.is_open() || items_.empty()) {
        return;
    }

    const std::int32_t top = center_y_ - height_ / 2;
    for (std::size_t i = 0; i < items_.size(); ++i) {
        const std::size_t font_idx =
            (i == cursor_) ? 1U : static_cast<std::size_t>(items_[i].unselected_font_index);
        if (font_idx >= assets.menu_fonts.size() || !assets.menu_fonts[font_idx].valid()) {
            continue;
        }
        const std::int32_t item_cy =
            top + kPadding + kGlyphHeight / 2 +
            static_cast<std::int32_t>(i) * (kGlyphHeight + kPadding);
        assets.menu_fonts[font_idx].draw_text(fb, center_x_, item_cy, items_[i].label, true);
    }
}

}  // namespace smashset
