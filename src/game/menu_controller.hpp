#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/audio_events.hpp"
#include "core/framebuffer.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "game/menu_assets.hpp"
#include "game/menu_window.hpp"

namespace smashset {

struct MenuItem {
    std::string label;
    std::uint8_t unselected_font_index = 0;
    bool locked = false;
};

struct MenuUpdateResult {
    bool cursor_changed = false;
    std::optional<std::size_t> confirmed_index;
    bool cancelled = false;
    bool locked_rejected = false;
};

/// Menu cursor, auto-sizing frame, key repeat, and item drawing matching CMenuBase (0x00443b50).
class MenuController {
public:
    static constexpr std::int32_t kPadding = 10;
    static constexpr std::int32_t kGlyphWidth = 24;
    static constexpr std::int32_t kGlyphHeight = 24;
    static constexpr std::uint32_t kRepeatDelayFrames = 18;
    static constexpr std::uint32_t kRepeatIntervalStep = 4;

    void configure(std::int32_t center_x,
                   std::int32_t center_y,
                   WindowRect restored_window,
                   std::vector<MenuItem> items,
                   std::size_t initial_cursor = 0,
                   bool cancel_focuses_last = false);

    void close_from(WindowRect restored_window,
                    std::int32_t center_x = 320,
                    std::int32_t center_y = 240);

    [[nodiscard]] MenuUpdateResult tick(const KeyStateTracker& keys,
                                        const KeyConfig& config,
                                        std::vector<AudioCommand>& audio_out);

    void render(Framebuffer& fb, const MenuAssets& assets) const noexcept;

    [[nodiscard]] std::size_t cursor() const noexcept { return cursor_; }
    [[nodiscard]] bool is_open() const noexcept { return window_.is_open(); }
    [[nodiscard]] WindowRect current_window_rect() const noexcept { return window_.current_rect(); }
    [[nodiscard]] std::int32_t width() const noexcept { return width_; }
    [[nodiscard]] std::int32_t height() const noexcept { return height_; }

private:
    void move_cursor(std::ptrdiff_t delta, std::vector<AudioCommand>& audio_out);

    MenuWindow window_;
    std::vector<MenuItem> items_;
    std::int32_t center_x_ = 320;
    std::int32_t center_y_ = 240;
    std::int32_t width_ = 0;
    std::int32_t height_ = 0;
    std::size_t cursor_ = 0;
    std::uint32_t repeat_timer_ = 0;
    bool cancel_focuses_last_ = false;
};

}  // namespace smashset
