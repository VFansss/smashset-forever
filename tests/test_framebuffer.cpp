#include <cstdint>

#include "core/bmp_loader.hpp"
#include "core/framebuffer.hpp"
#include "test_harness.hpp"

namespace {

smashset::BmpImage make_indexed_sprite(std::int32_t w,
                                       std::int32_t h,
                                       std::uint8_t key_idx,
                                       smashset::Color32 fg_color) {
    smashset::BmpImage img;
    img.width = w;
    img.height = h;
    img.bpp = 8;
    img.palette.resize(256, smashset::Color32{0, 0, 0, 255});
    img.palette[1] = fg_color;
    img.indices.assign(static_cast<std::size_t>(w * h), key_idx);
    img.pixels.assign(static_cast<std::size_t>(w * h), smashset::Color32{0, 0, 0, 255});

    // Diagonal foreground stripe so clipping offsets are clearly observable.
    for (std::int32_t y = 0; y < h; ++y) {
        for (std::int32_t x = 0; x < w; ++x) {
            if (x == y) {
                const std::size_t pos = static_cast<std::size_t>(y * w + x);
                img.indices[pos] = 1;
                img.pixels[pos] = fg_color;
            }
        }
    }
    return img;
}

}  // namespace

TEST_CASE("Framebuffer clear, bounds-checked pixels, and fill_rect clipping") {
    smashset::Framebuffer fb(8, 6);
    const smashset::Color32 bg{10, 20, 30, 255};
    fb.clear(bg);

    CHECK(fb.get_pixel(0, 0) == bg);
    CHECK(fb.get_pixel(7, 5) == bg);
    CHECK((fb.get_pixel(-1, 0) == smashset::Color32{0, 0, 0, 0}));
    CHECK((fb.get_pixel(8, 5) == smashset::Color32{0, 0, 0, 0}));

    // Out-of-bounds set_pixel must safely be ignored.
    fb.set_pixel(-1, 2, smashset::Color32{255, 0, 0, 255});
    fb.set_pixel(8, 2, smashset::Color32{255, 0, 0, 255});
    fb.set_pixel(3, 4, smashset::Color32{255, 100, 50, 255});
    CHECK((fb.get_pixel(3, 4) == smashset::Color32{255, 100, 50, 255}));

    // Clipped rect overlapping top-left and bottom-right.
    const smashset::Color32 fill{99, 88, 77, 255};
    fb.fill_rect(smashset::Rect{-2, -1, 4, 3}, fill);
    CHECK(fb.get_pixel(0, 0) == fill);
    CHECK(fb.get_pixel(1, 1) == fill);
    CHECK(fb.get_pixel(2, 1) == bg);
    CHECK(fb.get_pixel(1, 2) == bg);
}

TEST_CASE("Framebuffer blit_image color-key and clipping") {
    smashset::Framebuffer fb(6, 6);
    const smashset::Color32 bg{12, 34, 56, 255};
    fb.clear(bg);

    const smashset::Color32 fg{250, 240, 10, 255};
    const smashset::BmpImage sprite = make_indexed_sprite(4, 4, 0, fg);

    // Blit with color key 0: only diagonal pixels (x==y) should overwrite bg.
    fb.blit_image(sprite, smashset::Rect{0, 0, 4, 4}, 1, 1, std::uint8_t{0});
    CHECK(fb.get_pixel(1, 1) == fg);
    CHECK(fb.get_pixel(2, 2) == fg);
    CHECK(fb.get_pixel(2, 1) == bg);
    CHECK(fb.get_pixel(1, 2) == bg);

    // Blit without color key at clipped negative destination.
    fb.clear(bg);
    fb.blit_image(sprite, smashset::Rect{0, 0, 4, 4}, -1, -1, std::nullopt);
    CHECK(fb.get_pixel(0, 0) == fg);  // src(1,1) -> dst(0,0)
    CHECK((fb.get_pixel(1, 0) == smashset::Color32{0, 0, 0, 255}));  // src(2,1) -> dst(1,0)
    CHECK(fb.get_pixel(3, 0) == bg);
}

TEST_CASE("Framebuffer fnv1a_hash is deterministic and sensitive to single-pixel changes") {
    smashset::Framebuffer fb1(16, 16);
    smashset::Framebuffer fb2(16, 16);

    fb1.clear(smashset::Color32{5, 10, 15, 255});
    fb2.clear(smashset::Color32{5, 10, 15, 255});
    CHECK(fb1.fnv1a_hash() == fb2.fnv1a_hash());

    fb2.set_pixel(15, 15, smashset::Color32{5, 10, 16, 255});
    CHECK(fb1.fnv1a_hash() != fb2.fnv1a_hash());
}

TEST_CASE("Framebuffer blit_image_color_key skips RGB(0,0,0) across multiple palette indices") {
    smashset::Framebuffer fb(4, 2);
    const smashset::Color32 bg{25, 50, 75, 255};
    fb.clear(bg);

    smashset::BmpImage img;
    img.width = 4;
    img.height = 1;
    img.bpp = 8;
    img.palette.resize(256, smashset::Color32{0, 0, 0, 255});
    const smashset::Color32 fg{240, 180, 40, 255};
    img.palette[0] = smashset::Color32{0, 0, 0, 255};
    img.palette[64] = smashset::Color32{0, 0, 0, 255};
    img.palette[5] = fg;
    img.indices = {0, 64, 5, 64};
    img.pixels = {img.palette[0], img.palette[64], img.palette[5], img.palette[64]};

    fb.blit_image_color_key(img, smashset::Rect{0, 0, 4, 1}, 0, 0);
    CHECK(fb.get_pixel(0, 0) == bg);
    CHECK(fb.get_pixel(1, 0) == bg);
    CHECK(fb.get_pixel(2, 0) == fg);
    CHECK(fb.get_pixel(3, 0) == bg);
}
