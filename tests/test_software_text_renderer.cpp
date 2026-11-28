#include <algorithm>
#include <cstdint>

#include "core/framebuffer.hpp"
#include "core/software_text_renderer.hpp"
#include "core/types.hpp"
#include "test_harness.hpp"

TEST_CASE("SoftwareTextRenderer loads GNU Unifont JP subset and covers ASCII, Italian accents, and Kanji") {
    smashset::SoftwareTextRenderer renderer;
    CHECK(renderer.name() == "SoftwareTextRenderer");
    CHECK(renderer.glyph_count() > 6000U);

    // Basic ASCII, Italian accented vowels, Japanese Kana, Kanji, and replacement glyph.
    CHECK(renderer.has_glyph(U'A'));
    CHECK(renderer.has_glyph(0x00E0U));  // à
    CHECK(renderer.has_glyph(0x00E8U));  // è
    CHECK(renderer.has_glyph(0x00E9U));  // é
    CHECK(renderer.has_glyph(0x00ECU));  // ì
    CHECK(renderer.has_glyph(0x00F2U));  // ò
    CHECK(renderer.has_glyph(0x00F9U));  // ù
    CHECK(renderer.has_glyph(0x3042U));  // あ
    CHECK(renderer.has_glyph(0x30A2U));  // ア
    CHECK(renderer.has_glyph(0x65E5U));  // 日
    CHECK(renderer.has_glyph(0x266AU));  // ♪
    CHECK(renderer.has_glyph(0xFFFDU));  // 
}

TEST_CASE("SoftwareTextRenderer draws crisp foreground + 1px RGB(50,50,50) outline and honors clip rect") {
    smashset::SoftwareTextRenderer renderer;
    smashset::Framebuffer fb(128, 32);
    fb.clear(smashset::Color32{0, 0, 0, 255});

    const smashset::Color32 fg{255, 255, 255, 255};
    const smashset::Color32 outline{50, 50, 50, 255};
    const smashset::Color32 black{0, 0, 0, 255};
    renderer.draw_outlined_text(fb, 4, 4, "Città 日本語", fg);

    std::size_t fg_count = 0U;
    std::size_t outline_count = 0U;
    for (std::int32_t y = 0; y < fb.height(); ++y) {
        for (std::int32_t x = 0; x < fb.width(); ++x) {
            const smashset::Color32 px = fb.get_pixel(x, y);
            if (px == fg) {
                ++fg_count;
            } else if (px == outline) {
                ++outline_count;
            }
        }
    }
    CHECK(fg_count > 40U);
    CHECK(outline_count > 40U);

    // Verify clip rect confines all drawn pixels.
    fb.clear(black);
    const smashset::Rect clip{10, 4, 16, 12};
    renderer.draw_outlined_text(fb, 4, 4, "SMASH SET!", smashset::Color32{255, 220, 40, 255}, clip);
    for (std::int32_t y = 0; y < fb.height(); ++y) {
        for (std::int32_t x = 0; x < fb.width(); ++x) {
            const bool inside = (x >= clip.x && x < clip.x + clip.w &&
                                 y >= clip.y && y < clip.y + clip.h);
            if (!inside) {
                CHECK(fb.get_pixel(x, y) == black);
            }
        }
    }

    // Invalid UTF-8 does not crash and renders fallback glyph cleanly.
    const std::string bad_utf8("A\xFF\xFEZ", 4U);
    renderer.draw_outlined_text(fb, 2, 2, bad_utf8, fg);
}
