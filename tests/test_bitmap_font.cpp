#include <cstdint>

#include "core/bitmap_font.hpp"
#include "core/bmp_loader.hpp"
#include "core/framebuffer.hpp"
#include "test_harness.hpp"

namespace {

smashset::BmpImage make_synthetic_font_sheet(std::int32_t glyph_w, std::int32_t glyph_h) {
    smashset::BmpImage img;
    img.width = glyph_w * 8;
    img.height = glyph_h * 12;
    img.bpp = 8;
    img.palette.resize(256, smashset::Color32{0, 0, 0, 255});
    img.pixels.assign(static_cast<std::size_t>(img.width * img.height),
                      smashset::Color32{0, 0, 0, 255});

    auto put = [&](std::int32_t x, std::int32_t y, smashset::Color32 c) {
        img.pixels[static_cast<std::size_t>(y * img.width + x)] = c;
    };

    // Draw distinct glyph pixels (with dark outline on left edge, white core in center) for
    // '!' (0x21 -> idx 1 -> col 1, row 0), '0' (0x30 -> idx 16 -> col 0, row 2),
    // 'A' (0x41 -> idx 33 -> col 1, row 4), 'B' (0x42 -> idx 34 -> col 2, row 4).
    const smashset::Color32 outline{24, 24, 24, 255};
    const smashset::Color32 fg{255, 255, 255, 255};

    auto mark_glyph = [&](unsigned char ch, smashset::Color32 core) {
        const auto idx = static_cast<std::int32_t>(ch - 0x20U);
        const std::int32_t gx = (idx % 8) * glyph_w;
        const std::int32_t gy = (idx / 8) * glyph_h;
        put(gx, gy, outline);
        put(gx + 1, gy + 1, core);
    };

    mark_glyph('!', fg);
    mark_glyph('0', fg);
    mark_glyph('A', smashset::Color32{255, 100, 50, 255});
    mark_glyph('B', fg);
    return img;
}

}  // namespace

TEST_CASE("BitmapFont slices 8x12 grid, skips spaces, and centers text") {
    smashset::BitmapFont font;
    REQUIRE(font.load(make_synthetic_font_sheet(8, 9)));
    CHECK(font.glyph_width() == 8);
    CHECK(font.glyph_height() == 9);

    smashset::Framebuffer fb(64, 32);
    const smashset::Color32 bg{10, 20, 30, 255};
    fb.clear(bg);

    // Space between '!' and '0' must leave dst_x=8..15 untouched.
    font.draw_text(fb, 4, 2, "! 0", false);
    CHECK((fb.get_pixel(5, 3) == smashset::Color32{255, 255, 255, 255}));
    CHECK(fb.get_pixel(13, 3) == bg);
    CHECK((fb.get_pixel(21, 3) == smashset::Color32{255, 255, 255, 255}));

    // Centered 2-char "AB" at (32, 16) spans x=[24..40), y=[12..21).
    fb.clear(bg);
    font.draw_text(fb, 32, 16, "AB", true);
    CHECK((fb.get_pixel(25, 13) == smashset::Color32{255, 100, 50, 255}));
    CHECK((fb.get_pixel(33, 13) == smashset::Color32{255, 255, 255, 255}));
    CHECK(fb.get_pixel(23, 13) == bg);
}

TEST_CASE("BitmapFont draw_text_tinted preserves dark outline and applies tint + clipping") {
    smashset::BitmapFont font;
    REQUIRE(font.load(make_synthetic_font_sheet(8, 9)));

    smashset::Framebuffer fb(32, 24);
    const smashset::Color32 bg{5, 10, 15, 255};
    fb.clear(bg);

    const smashset::Color32 yellow{255, 255, 100, 255};
    const smashset::Rect clip{0, 0, 10, 24};
    font.draw_text_tinted(fb, 0, 0, "BB", yellow, false, clip);

    CHECK((fb.get_pixel(0, 0) == smashset::Color32{40, 40, 40, 255}));
    CHECK(fb.get_pixel(1, 1) == yellow);
    // Outline at x=8 is inside clip, core at x=9 is inside clip; any further glyphs would clip.
    CHECK((fb.get_pixel(8, 0) == smashset::Color32{40, 40, 40, 255}));
    CHECK(fb.get_pixel(9, 1) == yellow);

    // Clip excluding left char leaves only pixels within clip_rect.
    fb.clear(bg);
    font.draw_text_tinted(fb, 0, 0, "BB", yellow, false, smashset::Rect{8, 0, 8, 12});
    CHECK(fb.get_pixel(1, 1) == bg);
    CHECK(fb.get_pixel(9, 1) == yellow);
}
