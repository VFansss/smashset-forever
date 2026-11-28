#pragma once

#include <cstdint>

#include "core/framebuffer.hpp"
#include "game/menu_assets.hpp"

namespace smashset {

struct WindowRect {
    std::int32_t cx = 320;
    std::int32_t cy = 240;
    std::int32_t w = 0;
    std::int32_t h = 0;

    bool operator==(const WindowRect&) const = default;
};

/// 10-frame animated menu border frame matching CMenuWindow (0x00449260).
class MenuWindow {
public:
    static constexpr std::int32_t kMorphDurationFrames = 10;

    void set_current(WindowRect rect) noexcept;
    void animate_to(WindowRect target) noexcept;
    void tick() noexcept;
    void render(Framebuffer& fb, const MenuAssets& assets) const noexcept;

    [[nodiscard]] WindowRect current_rect() const noexcept { return current_; }
    [[nodiscard]] WindowRect target_rect() const noexcept { return target_; }
    [[nodiscard]] bool is_open() const noexcept { return is_open_; }
    [[nodiscard]] bool is_closed() const noexcept { return is_closed_; }

private:
    WindowRect start_{320, 240, 0, 0};
    WindowRect current_{320, 240, 0, 0};
    WindowRect target_{320, 240, 0, 0};
    std::int32_t step_ = -1;
    std::int32_t duration_ = kMorphDurationFrames;
    bool is_open_ = false;
    bool is_closed_ = true;
};

}  // namespace smashset
