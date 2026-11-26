#include "core/bitmap_font.hpp"

namespace smashset {

namespace {

constexpr std::int32_t kSheetCols = 8;
constexpr std::int32_t kSheetRows = 12;
constexpr Color32 kColorKeyBlack{0, 0, 0, 255};

}  // namespace

bool BitmapFont::load(BmpImage image) {
    if (image.width < kSheetCols || image.height < kSheetRows || image.pixels.empty()) {
        reset();
        return false;
    }

    glyph_w_ = image.width / kSheetCols;
    glyph_h_ = image.height / kSheetRows;
    if (glyph_w_ <= 0 || glyph_h_ <= 0) {
        reset();
        return false;
    }

    image_ = std::move(image);
    return true;
}

void BitmapFont::reset() noexcept {
    image_.reset();
    glyph_w_ = 0;
    glyph_h_ = 0;
}

void BitmapFont::draw_text(Framebuffer& fb,
                           std::int32_t x,
                           std::int32_t y,
                           std::string_view text,
                           bool centered,
                           std::optional<Rect> clip_rect) const noexcept {
    draw_glyphs(fb, x, y, text, centered, std::nullopt, clip_rect);
}

void BitmapFont::draw_text_tinted(Framebuffer& fb,
                                  std::int32_t x,
                                  std::int32_t y,
                                  std::string_view text,
                                  Color32 tint,
                                  bool centered,
                                  std::optional<Rect> clip_rect) const noexcept {
    draw_glyphs(fb, x, y, text, centered, tint, clip_rect);
}

void BitmapFont::draw_glyphs(Framebuffer& fb,
                             std::int32_t x,
                             std::int32_t y,
                             std::string_view text,
                             bool centered,
                             std::optional<Color32> tint,
                             std::optional<Rect> clip_rect) const noexcept {
    if (!image_.has_value() || glyph_w_ <= 0 || glyph_h_ <= 0) {
        return;
    }

    std::int32_t start_x = x;
    std::int32_t dst_y = y;
    if (centered) {
        // Matches SmashSet's CFont (0x0044104f) combined with CDraw center mode (0x0044bc51).
        const auto len = static_cast<std::int32_t>(text.size());
        start_x = x - ((len * glyph_w_) / 2 - glyph_w_ / 2) - glyph_w_ / 2;
        dst_y = y - glyph_h_ / 2;
    }

    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto ch = static_cast<unsigned char>(text[i]);
        if (ch <= 0x20U || ch >= 0x80U) {
            continue;
        }

        const auto index = static_cast<std::int32_t>(ch - 0x20U);
        const Rect src_rect{
            (index % kSheetCols) * glyph_w_,
            (index / kSheetCols) * glyph_h_,
            glyph_w_,
            glyph_h_,
        };
        const std::int32_t dst_x = start_x + static_cast<std::int32_t>(i) * glyph_w_;

        if (tint.has_value()) {
            fb.blit_image_tinted_color_key(
                *image_, src_rect, dst_x, dst_y, *tint, kColorKeyBlack, clip_rect);
        } else {
            fb.blit_image_color_key(
                *image_, src_rect, dst_x, dst_y, kColorKeyBlack, clip_rect);
        }
    }
}

}  // namespace smashset
