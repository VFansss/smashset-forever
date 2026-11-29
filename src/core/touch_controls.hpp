#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "core/types.hpp"

namespace smashset {

/// On-screen touch controls for phones and handhelds (Android), laid out in the side bands left
/// free by the letterboxed 4:3 picture on wide screens. Pure, platform-free logic: the host feeds
/// finger events in output pixels and reads back a virtual P1 pad plus what to draw.
///
/// Left band:  item group 1-4 (top), Up, Down.   Right band: item group 5-8 (top), Back, Forward.
/// Up/Down and Back/Forward are zones a finger may slide between (no need to lift it). Back only
/// fires after being held for kBackHoldMs, so an edge swipe for the system bars never triggers it. An
/// item button is held and dragged once in a direction: Down/Right/Up/Left (counterclockwise from the
/// bottom) use slot 1-4 (left) or 5-8 (right).
class TouchControls {
public:
    enum class Button : std::uint8_t { ItemsLow, Up, Down, ItemsHigh, Back, Forward };
    static constexpr std::size_t kButtonCount = 6;

    /// Drag direction picked on an item button, in slot order: Down is the first slot of the group,
    /// then counterclockwise (Right, Up, Left).
    enum class Direction : std::uint8_t { Down, Right, Up, Left };

    /// How long Back must be held before it acts.
    static constexpr std::uint64_t kBackHoldMs = 1000;

    struct ButtonVisual {
        Button button = Button::Up;
        float cx = 0.0f;
        float cy = 0.0f;
        float radius = 0.0f;
        bool pressed = false;
        /// Hold-to-act buttons (Back): 0 when idle, rising to 1 when the action fires.
        float hold_progress = 0.0f;
    };

    /// Radial preview around an item button while it is held.
    struct ItemRadial {
        bool high_group = false;
        float cx = 0.0f;
        float cy = 0.0f;
        float radius = 0.0f;
        std::optional<Direction> selected;
    };

    /// Lays the controls out for an output of `width` x `height` pixels. `pixels_per_dp` keeps the
    /// buttons at a usable physical size (density-independent pixels, 160 dpi based).
    void set_layout(float width, float height, float pixels_per_dp) noexcept;

    /// Monotonic clock in milliseconds, set by the host before feeding events and reading the pad.
    void set_time_ms(std::uint64_t now_ms) noexcept { now_ms_ = now_ms; }

    void finger_down(std::int64_t finger, float x, float y) noexcept;
    void finger_move(std::int64_t finger, float x, float y) noexcept;
    void finger_up(std::int64_t finger) noexcept;
    /// Releases every finger (focus loss, app sent to background).
    void release_all() noexcept;

    /// Virtual P1 pad for the current touches (to be OR-ed with a physical P1 pad).
    [[nodiscard]] PlayerPadInput pad() const noexcept;
    [[nodiscard]] bool any_finger_down() const noexcept;

    [[nodiscard]] std::array<ButtonVisual, kButtonCount> buttons() const noexcept;
    [[nodiscard]] std::optional<ItemRadial> item_radial() const noexcept;

    /// Width of each side band (0 when the screen is not wider than 4:3).
    [[nodiscard]] float band_width() const noexcept { return band_width_; }
    /// Width of each touch column (the band, or a minimum column over the picture on narrow
    /// screens).
    [[nodiscard]] float column_width() const noexcept { return column_; }

private:
    static constexpr std::size_t kMaxFingers = 10;

    struct Finger {
        bool active = false;
        std::int64_t id = 0;
        std::optional<Button> button;  // current zone; item buttons keep the finger until it lifts
        float start_x = 0.0f;
        float start_y = 0.0f;
        std::optional<Direction> drag;  // latched once per touch on item buttons
        std::uint64_t zone_since_ms = 0;  // when the finger entered its current zone
    };

    [[nodiscard]] std::optional<Button> hit_test(float x, float y) const noexcept;
    [[nodiscard]] ButtonVisual layout_of(Button button) const noexcept;
    [[nodiscard]] bool is_held(Button button) const noexcept;
    [[nodiscard]] float hold_progress(Button button) const noexcept;
    [[nodiscard]] bool fires(const Finger& finger) const noexcept;
    Finger* find(std::int64_t id) noexcept;
    void update_drag(Finger& finger, float x, float y) const noexcept;

    float width_ = 0.0f;
    float height_ = 0.0f;
    float band_width_ = 0.0f;
    float column_ = 0.0f;
    float radius_ = 0.0f;
    float drag_threshold_ = 0.0f;
    std::uint64_t now_ms_ = 0;
    std::array<Finger, kMaxFingers> fingers_{};
};

}  // namespace smashset
