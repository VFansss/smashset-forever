#include "core/framebuffer.hpp"

#include <algorithm>
#include <cstddef>

namespace smashset {

Framebuffer::Framebuffer(std::int32_t width, std::int32_t height)
    : width_(std::max<std::int32_t>(0, width)),
      height_(std::max<std::int32_t>(0, height)),
      pixels_(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_),
              Color32{0, 0, 0, 255}) {}

void Framebuffer::clear(Color32 color) noexcept {
    std::fill(pixels_.begin(), pixels_.end(), color);
}

void Framebuffer::set_pixel(std::int32_t x, std::int32_t y, Color32 color) noexcept {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) {
        return;
    }
    pixels_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
            static_cast<std::size_t>(x)] = color;
}

Color32 Framebuffer::get_pixel(std::int32_t x, std::int32_t y) const noexcept {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) {
        return Color32{0, 0, 0, 0};
    }
    return pixels_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
                   static_cast<std::size_t>(x)];
}

void Framebuffer::fill_rect(Rect rect, Color32 color) noexcept {
    if (rect.w <= 0 || rect.h <= 0 || width_ <= 0 || height_ <= 0) {
        return;
    }

    const std::int32_t x0 = std::max<std::int32_t>(0, rect.x);
    const std::int32_t y0 = std::max<std::int32_t>(0, rect.y);
    const std::int32_t x1 = std::min<std::int32_t>(width_, rect.x + rect.w);
    const std::int32_t y1 = std::min<std::int32_t>(height_, rect.y + rect.h);

    if (x0 >= x1 || y0 >= y1) {
        return;
    }

    for (std::int32_t y = y0; y < y1; ++y) {
        const std::size_t row_start =
            static_cast<std::size_t>(y) * static_cast<std::size_t>(width_);
        std::fill(pixels_.begin() + static_cast<std::ptrdiff_t>(row_start + x0),
                  pixels_.begin() + static_cast<std::ptrdiff_t>(row_start + x1),
                  color);
    }
}

void Framebuffer::blit_image(const BmpImage& src,
                             Rect src_rect,
                             std::int32_t dst_x,
                             std::int32_t dst_y,
                             std::optional<std::uint8_t> color_key_index) noexcept {
    if (src.width <= 0 || src.height <= 0 || src.pixels.empty()) {
        return;
    }
    if (src_rect.w <= 0 || src_rect.h <= 0 || width_ <= 0 || height_ <= 0) {
        return;
    }

    std::int32_t sx = src_rect.x;
    std::int32_t sy = src_rect.y;
    std::int32_t copy_w = src_rect.w;
    std::int32_t copy_h = src_rect.h;
    std::int32_t dx = dst_x;
    std::int32_t dy = dst_y;

    if (sx < 0) {
        dx -= sx;
        copy_w += sx;
        sx = 0;
    }
    if (sy < 0) {
        dy -= sy;
        copy_h += sy;
        sy = 0;
    }
    if (sx + copy_w > src.width) {
        copy_w = src.width - sx;
    }
    if (sy + copy_h > src.height) {
        copy_h = src.height - sy;
    }

    if (dx < 0) {
        sx -= dx;
        copy_w += dx;
        dx = 0;
    }
    if (dy < 0) {
        sy -= dy;
        copy_h += dy;
        dy = 0;
    }
    if (dx + copy_w > width_) {
        copy_w = width_ - dx;
    }
    if (dy + copy_h > height_) {
        copy_h = height_ - dy;
    }

    if (copy_w <= 0 || copy_h <= 0) {
        return;
    }

    const bool use_color_key = color_key_index.has_value() && !src.indices.empty();
    const std::uint8_t key = color_key_index.value_or(0);

    for (std::int32_t row = 0; row < copy_h; ++row) {
        const std::size_t src_row =
            static_cast<std::size_t>(sy + row) * static_cast<std::size_t>(src.width) +
            static_cast<std::size_t>(sx);
        const std::size_t dst_row =
            static_cast<std::size_t>(dy + row) * static_cast<std::size_t>(width_) +
            static_cast<std::size_t>(dx);

        if (use_color_key) {
            for (std::int32_t col = 0; col < copy_w; ++col) {
                const std::size_t s_idx = src_row + static_cast<std::size_t>(col);
                if (src.indices[s_idx] == key) {
                    continue;
                }
                pixels_[dst_row + static_cast<std::size_t>(col)] = src.pixels[s_idx];
            }
        } else {
            std::copy_n(src.pixels.begin() + static_cast<std::ptrdiff_t>(src_row),
                        static_cast<std::size_t>(copy_w),
                        pixels_.begin() + static_cast<std::ptrdiff_t>(dst_row));
        }
    }
}

std::uint64_t Framebuffer::fnv1a_hash() const noexcept {
    constexpr std::uint64_t kFnvOffsetBasis = 14695981039346656037ULL;
    constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

    std::uint64_t hash = kFnvOffsetBasis;
    for (const Color32& px : pixels_) {
        const std::uint8_t bytes[4] = {px.r, px.g, px.b, px.a};
        for (const std::uint8_t b : bytes) {
            hash ^= b;
            hash *= kFnvPrime;
        }
    }
    return hash;
}

}  // namespace smashset
