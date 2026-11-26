#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "core/bmp_loader.hpp"
#include "core/types.hpp"

namespace smashset {

class Framebuffer {
public:
    Framebuffer(std::int32_t width, std::int32_t height);

    [[nodiscard]] std::int32_t width() const noexcept { return width_; }
    [[nodiscard]] std::int32_t height() const noexcept { return height_; }
    [[nodiscard]] std::span<const Color32> pixels() const noexcept { return pixels_; }

    void clear(Color32 color) noexcept;
    void set_pixel(std::int32_t x, std::int32_t y, Color32 color) noexcept;
    [[nodiscard]] Color32 get_pixel(std::int32_t x, std::int32_t y) const noexcept;
    void fill_rect(Rect rect, Color32 color) noexcept;
    void draw_line(std::int32_t x0,
                   std::int32_t y0,
                   std::int32_t x1,
                   std::int32_t y1,
                   Color32 color) noexcept;

    void blit_image(const BmpImage& src,
                    Rect src_rect,
                    std::int32_t dst_x,
                    std::int32_t dst_y,
                    std::optional<std::uint8_t> color_key_index = std::nullopt) noexcept;

    void blit_image_color_key(const BmpImage& src,
                              Rect src_rect,
                              std::int32_t dst_x,
                              std::int32_t dst_y,
                              Color32 transparent_rgb = Color32{0, 0, 0, 255},
                              std::optional<Rect> clip_rect = std::nullopt) noexcept;

    void blit_image_tinted_color_key(const BmpImage& src,
                                     Rect src_rect,
                                     std::int32_t dst_x,
                                     std::int32_t dst_y,
                                     Color32 tint,
                                     Color32 transparent_rgb = Color32{0, 0, 0, 255},
                                     std::optional<Rect> clip_rect = std::nullopt) noexcept;

    /// Draws a status gauge fill masked by GaugeClipper (white = transparent, non-white = erase).
    void blit_gauge_clipped(const BmpImage& fill,
                            const BmpImage& clipper,
                            std::int32_t dst_x,
                            std::int32_t dst_y,
                            std::int32_t fill_offset) noexcept;

    [[nodiscard]] std::uint64_t fnv1a_hash() const noexcept;

private:
    std::int32_t width_ = 0;
    std::int32_t height_ = 0;
    std::vector<Color32> pixels_;
};

}  // namespace smashset
