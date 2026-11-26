#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "core/bmp_loader.hpp"
#include "core/framebuffer.hpp"
#include "core/types.hpp"

namespace smashset {

/// Renders 8x12 ASCII sprite-sheet fonts (Font1..4, FontM1..3, FontMini) with RGB(0,0,0) color-key.
class BitmapFont {
public:
    BitmapFont() = default;

    bool load(BmpImage image);
    void reset() noexcept;

    [[nodiscard]] bool valid() const noexcept { return image_.has_value(); }
    [[nodiscard]] std::int32_t glyph_width() const noexcept { return glyph_w_; }
    [[nodiscard]] std::int32_t glyph_height() const noexcept { return glyph_h_; }

    void draw_text(Framebuffer& fb,
                   std::int32_t x,
                   std::int32_t y,
                   std::string_view text,
                   bool centered = false,
                   std::optional<Rect> clip_rect = std::nullopt) const noexcept;

    void draw_text_tinted(Framebuffer& fb,
                          std::int32_t x,
                          std::int32_t y,
                          std::string_view text,
                          Color32 tint,
                          bool centered = false,
                          std::optional<Rect> clip_rect = std::nullopt) const noexcept;

private:
    void draw_glyphs(Framebuffer& fb,
                     std::int32_t x,
                     std::int32_t y,
                     std::string_view text,
                     bool centered,
                     std::optional<Color32> tint,
                     std::optional<Rect> clip_rect) const noexcept;

    std::optional<BmpImage> image_;
    std::int32_t glyph_w_ = 0;
    std::int32_t glyph_h_ = 0;
};

}  // namespace smashset
