#include "core/touch_controls.hpp"

#include <algorithm>
#include <cmath>

namespace smashset {
namespace {

// Vertical split of each side column (fractions of the output height).
constexpr float kItemsZoneEnd = 0.36F;  // item button: top
constexpr float kMiddleZoneEnd = 0.68F;  // Up (left) / Back (right): middle; Down / Forward: bottom

// Physical sizes in dp (Android guidelines: touch targets of at least 48 dp).
constexpr float kMinColumnDp = 96.0F;
constexpr float kMinRadiusDp = 30.0F;
constexpr float kMaxRadiusDp = 56.0F;

[[nodiscard]] bool is_item_button(TouchControls::Button button) noexcept {
    return button == TouchControls::Button::ItemsLow || button == TouchControls::Button::ItemsHigh;
}

}  // namespace

void TouchControls::set_layout(float width, float height, float pixels_per_dp) noexcept {
    width_ = std::max(width, 1.0F);
    height_ = std::max(height, 1.0F);
    const float dp = std::max(pixels_per_dp, 0.5F);
    const float picture_width = height_ * 4.0F / 3.0F;
    band_width_ = std::max(0.0F, (width_ - picture_width) / 2.0F);

    // Controls live in the side bands; on screens close to 4:3 they get a minimum column over the
    // picture.
    column_ = std::min(std::max(band_width_, kMinColumnDp * dp), width_ / 4.0F);
    radius_ = std::clamp(std::min(column_ * 0.40F, height_ * 0.12F), kMinRadiusDp * dp,
                         kMaxRadiusDp * dp);
    drag_threshold_ = radius_ * 0.6F;
}

std::optional<TouchControls::Button> TouchControls::hit_test(float x, float y) const noexcept {
    const bool left = x < column_;
    const bool right = x > width_ - column_;
    if (!left && !right) {
        return std::nullopt;
    }
    const float v = y / height_;
    if (v < kItemsZoneEnd) {
        return left ? Button::ItemsLow : Button::ItemsHigh;
    }
    if (v < kMiddleZoneEnd) {
        return left ? Button::Up : Button::Back;
    }
    return left ? Button::Down : Button::Forward;
}

TouchControls::ButtonVisual TouchControls::layout_of(Button button) const noexcept {
    const float left_x = column_ / 2.0F;
    const float right_x = width_ - column_ / 2.0F;
    const float top_y = height_ * (kItemsZoneEnd / 2.0F);
    const float middle_y = height_ * ((kItemsZoneEnd + kMiddleZoneEnd) / 2.0F);
    const float bottom_y = height_ * ((kMiddleZoneEnd + 1.0F) / 2.0F);

    ButtonVisual visual;
    visual.button = button;
    visual.radius = radius_;
    switch (button) {
    case Button::ItemsLow:
        visual.cx = left_x;
        visual.cy = top_y;
        break;
    case Button::Up:
        visual.cx = left_x;
        visual.cy = middle_y;
        break;
    case Button::Down:
        visual.cx = left_x;
        visual.cy = bottom_y;
        break;
    case Button::ItemsHigh:
        visual.cx = right_x;
        visual.cy = top_y;
        break;
    case Button::Back:
        visual.cx = right_x;
        visual.cy = middle_y;
        break;
    case Button::Forward:
        visual.cx = right_x;
        visual.cy = bottom_y;
        break;
    }
    visual.pressed = is_held(button);
    visual.hold_progress = hold_progress(button);
    return visual;
}

TouchControls::Finger* TouchControls::find(std::int64_t id) noexcept {
    for (Finger& finger : fingers_) {
        if (finger.active && finger.id == id) {
            return &finger;
        }
    }
    return nullptr;
}

void TouchControls::finger_down(std::int64_t finger, float x, float y) noexcept {
    Finger* slot = find(finger);
    if (slot == nullptr) {
        for (Finger& candidate : fingers_) {
            if (!candidate.active) {
                slot = &candidate;
                break;
            }
        }
    }
    if (slot == nullptr) {
        return;  // more fingers than we track
    }
    *slot = Finger{};
    slot->active = true;
    slot->id = finger;
    slot->button = hit_test(x, y);
    slot->start_x = x;
    slot->start_y = y;
    slot->zone_since_ms = now_ms_;
}

void TouchControls::update_drag(Finger& finger, float x, float y) const noexcept {
    if (finger.drag.has_value()) {
        return;  // one item per touch
    }
    const float dx = x - finger.start_x;
    const float dy = y - finger.start_y;
    if (std::hypot(dx, dy) < drag_threshold_) {
        return;
    }
    if (std::fabs(dx) > std::fabs(dy)) {
        finger.drag = dx > 0.0F ? Direction::Right : Direction::Left;
    } else {
        finger.drag = dy > 0.0F ? Direction::Down : Direction::Up;  // screen y grows downwards
    }
}

void TouchControls::finger_move(std::int64_t finger, float x, float y) noexcept {
    Finger* slot = find(finger);
    if (slot == nullptr || !slot->button.has_value()) {
        return;
    }
    if (is_item_button(*slot->button)) {
        update_drag(*slot, x, y);
        return;
    }
    // Up/Down and Back/Forward: the finger slides between the zones of the side it started on,
    // wherever it drifts horizontally; the item zone above clamps to the middle button.
    const bool left_side = *slot->button == Button::Up || *slot->button == Button::Down;
    const bool lower = y / height_ >= kMiddleZoneEnd;
    Button zone = Button::Up;
    if (left_side) {
        zone = lower ? Button::Down : Button::Up;
    } else {
        zone = lower ? Button::Forward : Button::Back;
    }
    if (zone != *slot->button) {
        slot->button = zone;
        slot->zone_since_ms = now_ms_;  // a hold restarts when the finger slides onto the button
    }
}

void TouchControls::finger_up(std::int64_t finger) noexcept {
    if (Finger* slot = find(finger); slot != nullptr) {
        *slot = Finger{};
    }
}

void TouchControls::release_all() noexcept { fingers_.fill(Finger{}); }

bool TouchControls::is_held(Button button) const noexcept {
    return std::any_of(fingers_.begin(), fingers_.end(), [button](const Finger& finger) {
        return finger.active && finger.button == button;
    });
}

bool TouchControls::fires(const Finger& finger) const noexcept {
    if (finger.button != Button::Back) {
        return true;
    }
    return now_ms_ >= finger.zone_since_ms && now_ms_ - finger.zone_since_ms >= kBackHoldMs;
}

float TouchControls::hold_progress(Button button) const noexcept {
    if (button != Button::Back) {
        return 0.0F;
    }
    float best = 0.0F;
    for (const Finger& finger : fingers_) {
        if (finger.active && finger.button == button && now_ms_ >= finger.zone_since_ms) {
            const auto held = static_cast<float>(now_ms_ - finger.zone_since_ms);
            best = std::max(best, std::min(1.0F, held / static_cast<float>(kBackHoldMs)));
        }
    }
    return best;
}

bool TouchControls::any_finger_down() const noexcept {
    return std::any_of(fingers_.begin(), fingers_.end(), [](const Finger& f) { return f.active; });
}

PlayerPadInput TouchControls::pad() const noexcept {
    PlayerPadInput pad;
    pad.chord_items = true;
    for (const Finger& finger : fingers_) {
        if (!finger.active || !finger.button.has_value()) {
            continue;
        }
        switch (*finger.button) {
        case Button::Up:
            pad.up = true;
            break;
        case Button::Down:
            pad.down = true;
            break;
        case Button::Back:
            pad.cancel = fires(finger) || pad.cancel;
            break;
        case Button::Forward:
            pad.action = true;
            break;
        case Button::ItemsLow:
        case Button::ItemsHigh:
            if (*finger.button == Button::ItemsLow) {
                pad.item_group_low = true;
            } else {
                pad.item_group_high = true;
            }
            if (finger.drag.has_value()) {
                switch (*finger.drag) {
                case Direction::Down:
                    pad.down = true;
                    break;
                case Direction::Right:
                    pad.right = true;
                    break;
                case Direction::Up:
                    pad.up = true;
                    break;
                case Direction::Left:
                    pad.left = true;
                    break;
                }
            }
            break;
        }
    }
    return pad;
}

std::array<TouchControls::ButtonVisual, TouchControls::kButtonCount>
TouchControls::buttons() const noexcept {
    return {layout_of(Button::ItemsLow),  layout_of(Button::Up),   layout_of(Button::Down),
            layout_of(Button::ItemsHigh), layout_of(Button::Back), layout_of(Button::Forward)};
}

std::optional<TouchControls::ItemRadial> TouchControls::item_radial() const noexcept {
    for (const Finger& finger : fingers_) {
        if (!finger.active || !finger.button.has_value() || !is_item_button(*finger.button)) {
            continue;
        }
        const ButtonVisual anchor = layout_of(*finger.button);
        ItemRadial radial;
        radial.high_group = *finger.button == Button::ItemsHigh;
        radial.cx = anchor.cx;
        radial.cy = anchor.cy;
        radial.radius = radius_ * 1.6F;
        // Keep the four slot previews (radius * 0.3 each) on screen near the corners.
        const float margin = radial.radius * 1.35F;
        radial.cx = std::clamp(radial.cx, margin, std::max(margin, width_ - margin));
        radial.cy = std::clamp(radial.cy, margin, std::max(margin, height_ - margin));
        radial.selected = finger.drag;
        return radial;
    }
    return std::nullopt;
}

}  // namespace smashset
