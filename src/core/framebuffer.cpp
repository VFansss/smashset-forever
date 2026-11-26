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

namespace {

struct ClippedBlit {
    std::int32_t sx = 0;
    std::int32_t sy = 0;
    std::int32_t dx = 0;
    std::int32_t dy = 0;
    std::int32_t copy_w = 0;
    std::int32_t copy_h = 0;
};

[[nodiscard]] std::optional<ClippedBlit> clip_blit(const BmpImage& src,
                                                   Rect src_rect,
                                                   std::int32_t dst_x,
                                                   std::int32_t dst_y,
                                                   std::int32_t dst_width,
                                                   std::int32_t dst_height) noexcept {
    if (src.width <= 0 || src.height <= 0 || src.pixels.empty()) {
        return std::nullopt;
    }
    if (src_rect.w <= 0 || src_rect.h <= 0 || dst_width <= 0 || dst_height <= 0) {
        return std::nullopt;
    }

    ClippedBlit out{src_rect.x, src_rect.y, dst_x, dst_y, src_rect.w, src_rect.h};

    if (out.sx < 0) {
        out.dx -= out.sx;
        out.copy_w += out.sx;
        out.sx = 0;
    }
    if (out.sy < 0) {
        out.dy -= out.sy;
        out.copy_h += out.sy;
        out.sy = 0;
    }
    if (out.sx + out.copy_w > src.width) {
        out.copy_w = src.width - out.sx;
    }
    if (out.sy + out.copy_h > src.height) {
        out.copy_h = src.height - out.sy;
    }

    if (out.dx < 0) {
        out.sx -= out.dx;
        out.copy_w += out.dx;
        out.dx = 0;
    }
    if (out.dy < 0) {
        out.sy -= out.dy;
        out.copy_h += out.dy;
        out.dy = 0;
    }
    if (out.dx + out.copy_w > dst_width) {
        out.copy_w = dst_width - out.dx;
    }
    if (out.dy + out.copy_h > dst_height) {
        out.copy_h = dst_height - out.dy;
    }

    if (out.copy_w <= 0 || out.copy_h <= 0) {
        return std::nullopt;
    }
    return out;
}

}  // namespace

void Framebuffer::blit_image(const BmpImage& src,
                             Rect src_rect,
                             std::int32_t dst_x,
                             std::int32_t dst_y,
                             std::optional<std::uint8_t> color_key_index) noexcept {
    const auto clipped = clip_blit(src, src_rect, dst_x, dst_y, width_, height_);
    if (!clipped.has_value()) {
        return;
    }

    const bool use_color_key = color_key_index.has_value() && !src.indices.empty();
    const std::uint8_t key = color_key_index.value_or(0);

    for (std::int32_t row = 0; row < clipped->copy_h; ++row) {
        const std::size_t src_row =
            static_cast<std::size_t>(clipped->sy + row) * static_cast<std::size_t>(src.width) +
            static_cast<std::size_t>(clipped->sx);
        const std::size_t dst_row =
            static_cast<std::size_t>(clipped->dy + row) * static_cast<std::size_t>(width_) +
            static_cast<std::size_t>(clipped->dx);

        if (use_color_key) {
            for (std::int32_t col = 0; col < clipped->copy_w; ++col) {
                const std::size_t s_idx = src_row + static_cast<std::size_t>(col);
                if (src.indices[s_idx] == key) {
                    continue;
                }
                pixels_[dst_row + static_cast<std::size_t>(col)] = src.pixels[s_idx];
            }
        } else {
            std::copy_n(src.pixels.begin() + static_cast<std::ptrdiff_t>(src_row),
                        static_cast<std::size_t>(clipped->copy_w),
                        pixels_.begin() + static_cast<std::ptrdiff_t>(dst_row));
        }
    }
}

void Framebuffer::blit_image_color_key(const BmpImage& src,
                                       Rect src_rect,
                                       std::int32_t dst_x,
                                       std::int32_t dst_y,
                                       Color32 transparent_rgb) noexcept {
    const auto clipped = clip_blit(src, src_rect, dst_x, dst_y, width_, height_);
    if (!clipped.has_value()) {
        return;
    }

    for (std::int32_t row = 0; row < clipped->copy_h; ++row) {
        const std::size_t src_row =
            static_cast<std::size_t>(clipped->sy + row) * static_cast<std::size_t>(src.width) +
            static_cast<std::size_t>(clipped->sx);
        const std::size_t dst_row =
            static_cast<std::size_t>(clipped->dy + row) * static_cast<std::size_t>(width_) +
            static_cast<std::size_t>(clipped->dx);

        for (std::int32_t col = 0; col < clipped->copy_w; ++col) {
            const Color32 px = src.pixels[src_row + static_cast<std::size_t>(col)];
            if (px.r == transparent_rgb.r && px.g == transparent_rgb.g &&
                px.b == transparent_rgb.b) {
                continue;
            }
            pixels_[dst_row + static_cast<std::size_t>(col)] = px;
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
