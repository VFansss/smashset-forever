#pragma once

#include <cstdint>

#include "core/bmp_loader.hpp"
#include "core/framebuffer.hpp"
#include "game/menu_assets.hpp"

namespace smashset {

/// Scrolling tiled background and static HUD panels matching CBgScroller (0x0043e810).
class BgScroller {
public:
    BgScroller() = default;

    void reset(const BmpImage* tile, std::uint8_t direction_index) noexcept;
    void tick() noexcept;
    void render(Framebuffer& fb,
                const MenuAssets& assets,
                bool draw_panel2,
                bool simple_mode) const noexcept;

    [[nodiscard]] double pos_x() const noexcept { return pos_x_; }
    [[nodiscard]] double pos_y() const noexcept { return pos_y_; }
    [[nodiscard]] double vx() const noexcept { return vx_; }
    [[nodiscard]] double vy() const noexcept { return vy_; }
    [[nodiscard]] std::uint8_t direction() const noexcept { return direction_; }

private:
    const BmpImage* tile_ = nullptr;
    double pos_x_ = 0.0;
    double pos_y_ = 0.0;
    double vx_ = 0.0;
    double vy_ = 0.0;
    std::uint8_t direction_ = 0;
};

}  // namespace smashset
