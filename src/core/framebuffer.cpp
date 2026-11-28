#include "core/framebuffer.hpp"

#include <algorithm>
#include <cmath>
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

void Framebuffer::draw_line(std::int32_t x0,
                          std::int32_t y0,
                          std::int32_t x1,
                          std::int32_t y1,
                          Color32 color) noexcept {
    if (width_ <= 0 || height_ <= 0) {
        return;
    }

    const std::int32_t dx = std::abs(x1 - x0);
    const std::int32_t sx = (x0 < x1) ? 1 : -1;
    const std::int32_t dy = -std::abs(y1 - y0);
    const std::int32_t sy = (y0 < y1) ? 1 : -1;
    std::int32_t err = dx + dy;

    while (true) {
        set_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const std::int32_t e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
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
                                                   std::int32_t dst_height,
                                                   std::optional<Rect> clip_rect) noexcept {
    if (src.width <= 0 || src.height <= 0 || src.pixels.empty()) {
        return std::nullopt;
    }
    if (src_rect.w <= 0 || src_rect.h <= 0 || dst_width <= 0 || dst_height <= 0) {
        return std::nullopt;
    }

    std::int32_t bound_x0 = 0;
    std::int32_t bound_y0 = 0;
    std::int32_t bound_x1 = dst_width;
    std::int32_t bound_y1 = dst_height;
    if (clip_rect.has_value()) {
        bound_x0 = std::max<std::int32_t>(bound_x0, clip_rect->x);
        bound_y0 = std::max<std::int32_t>(bound_y0, clip_rect->y);
        bound_x1 = std::min<std::int32_t>(bound_x1, clip_rect->x + clip_rect->w);
        bound_y1 = std::min<std::int32_t>(bound_y1, clip_rect->y + clip_rect->h);
    }
    if (bound_x0 >= bound_x1 || bound_y0 >= bound_y1) {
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

    if (out.dx < bound_x0) {
        const std::int32_t delta = bound_x0 - out.dx;
        out.sx += delta;
        out.copy_w -= delta;
        out.dx = bound_x0;
    }
    if (out.dy < bound_y0) {
        const std::int32_t delta = bound_y0 - out.dy;
        out.sy += delta;
        out.copy_h -= delta;
        out.dy = bound_y0;
    }
    if (out.dx + out.copy_w > bound_x1) {
        out.copy_w = bound_x1 - out.dx;
    }
    if (out.dy + out.copy_h > bound_y1) {
        out.copy_h = bound_y1 - out.dy;
    }

    if (out.copy_w <= 0 || out.copy_h <= 0) {
        return std::nullopt;
    }
    return out;
}

[[nodiscard]] Color32 apply_font_tint(Color32 px, Color32 tint) noexcept {
    const std::uint8_t peak = std::max({px.r, px.g, px.b});
    // Preserve dark glyph outlines similar to GDI 0x323232 borders.
    if (peak <= 40U) {
        return Color32{40, 40, 40, 255};
    }
    return Color32{
        static_cast<std::uint8_t>((static_cast<std::uint32_t>(tint.r) * peak) / 255U),
        static_cast<std::uint8_t>((static_cast<std::uint32_t>(tint.g) * peak) / 255U),
        static_cast<std::uint8_t>((static_cast<std::uint32_t>(tint.b) * peak) / 255U),
        255,
    };
}

void blit_rgb_color_key_impl(std::vector<Color32>& dst_pixels,
                             std::int32_t dst_width,
                             std::int32_t dst_height,
                             const BmpImage& src,
                             Rect src_rect,
                             std::int32_t dst_x,
                             std::int32_t dst_y,
                             Color32 transparent_rgb,
                             std::optional<Color32> tint,
                             std::optional<Rect> clip_rect) noexcept {
    const auto clipped = clip_blit(src, src_rect, dst_x, dst_y, dst_width, dst_height, clip_rect);
    if (!clipped.has_value()) {
        return;
    }

    for (std::int32_t row = 0; row < clipped->copy_h; ++row) {
        const std::size_t src_row =
            static_cast<std::size_t>(clipped->sy + row) * static_cast<std::size_t>(src.width) +
            static_cast<std::size_t>(clipped->sx);
        const std::size_t dst_row =
            static_cast<std::size_t>(clipped->dy + row) * static_cast<std::size_t>(dst_width) +
            static_cast<std::size_t>(clipped->dx);

        for (std::int32_t col = 0; col < clipped->copy_w; ++col) {
            const Color32 px = src.pixels[src_row + static_cast<std::size_t>(col)];
            if (px.r == transparent_rgb.r && px.g == transparent_rgb.g &&
                px.b == transparent_rgb.b) {
                continue;
            }
            dst_pixels[dst_row + static_cast<std::size_t>(col)] =
                tint.has_value() ? apply_font_tint(px, *tint) : px;
        }
    }
}

}  // namespace

void Framebuffer::blit_image(const BmpImage& src,
                             Rect src_rect,
                             std::int32_t dst_x,
                             std::int32_t dst_y,
                             std::optional<std::uint8_t> color_key_index) noexcept {
    const auto clipped = clip_blit(src, src_rect, dst_x, dst_y, width_, height_, std::nullopt);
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
                                       Color32 transparent_rgb,
                                       std::optional<Rect> clip_rect) noexcept {
    blit_rgb_color_key_impl(pixels_,
                            width_,
                            height_,
                            src,
                            src_rect,
                            dst_x,
                            dst_y,
                            transparent_rgb,
                            std::nullopt,
                            clip_rect);
}

void Framebuffer::blit_image_tinted_color_key(const BmpImage& src,
                                              Rect src_rect,
                                              std::int32_t dst_x,
                                              std::int32_t dst_y,
                                              Color32 tint,
                                              Color32 transparent_rgb,
                                              std::optional<Rect> clip_rect) noexcept {
    blit_rgb_color_key_impl(pixels_,
                            width_,
                            height_,
                            src,
                            src_rect,
                            dst_x,
                            dst_y,
                            transparent_rgb,
                            tint,
                            clip_rect);
}

void Framebuffer::blit_gauge_clipped(const BmpImage& fill,
                                     const BmpImage& clipper,
                                     std::int32_t dst_x,
                                     std::int32_t dst_y,
                                     std::int32_t fill_offset) noexcept {
    if (fill.width <= 0 || fill.height <= 0 || fill.pixels.empty() || width_ <= 0 ||
        height_ <= 0) {
        return;
    }

    const bool has_clipper =
        clipper.width > 0 && clipper.height > 0 && !clipper.pixels.empty();
    const std::int32_t clip_shift_x = fill_offset / 2;

    const std::int32_t py_begin = std::max<std::int32_t>(0, -dst_y);
    const std::int32_t py_end = std::min<std::int32_t>(fill.height, height_ - dst_y);
    const std::int32_t px_begin = std::max<std::int32_t>(0, -dst_x);
    const std::int32_t px_end = std::min<std::int32_t>(fill.width, width_ - dst_x);
    if (px_begin >= px_end || py_begin >= py_end) {
        return;
    }

    for (std::int32_t py = py_begin; py < py_end; ++py) {
        const std::size_t src_row = static_cast<std::size_t>(py) * static_cast<std::size_t>(fill.width);
        const std::size_t dst_row =
            static_cast<std::size_t>(dst_y + py) * static_cast<std::size_t>(width_);
        const std::int32_t cy = py + fill_offset;
        const bool cy_in = has_clipper && cy >= 0 && cy < clipper.height;
        const std::size_t clip_row =
            cy_in ? static_cast<std::size_t>(cy) * static_cast<std::size_t>(clipper.width) : 0U;

        for (std::int32_t px = px_begin; px < px_end; ++px) {
            const Color32 px_color = fill.pixels[src_row + static_cast<std::size_t>(px)];
            if (px_color.r == 0U && px_color.g == 0U && px_color.b == 0U) {
                continue;
            }
            if (cy_in) {
                const std::int32_t cx = px - clip_shift_x;
                if (cx >= 0 && cx < clipper.width) {
                    const Color32 mask_px =
                        clipper.pixels[clip_row + static_cast<std::size_t>(cx)];
                    if (mask_px.r != 255U || mask_px.g != 255U || mask_px.b != 255U) {
                        continue;
                    }
                }
            }
            pixels_[dst_row + static_cast<std::size_t>(dst_x + px)] = px_color;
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
