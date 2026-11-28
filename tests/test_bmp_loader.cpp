#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>

#include "core/bmp_loader.hpp"
#include "test_harness.hpp"

namespace {

void push_u16_le(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
}

void push_u32_le(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

void push_i32_le(std::vector<std::uint8_t>& out, std::int32_t v) {
    push_u32_le(out, static_cast<std::uint32_t>(v));
}

std::vector<std::uint8_t> build_synthetic_bmp(std::int32_t width,
                                              std::int32_t height,
                                              std::uint16_t bpp,
                                              const std::vector<smashset::Color32>& palette,
                                              const std::vector<std::uint8_t>& pixel_rows_bytes,
                                              std::uint32_t compression = 0) {
    const std::uint32_t header_bytes = 14U + 40U;
    const std::uint32_t palette_bytes = static_cast<std::uint32_t>(palette.size() * 4U);
    const std::uint32_t pixel_offset = header_bytes + palette_bytes;
    const std::uint32_t file_size = pixel_offset + static_cast<std::uint32_t>(pixel_rows_bytes.size());

    std::vector<std::uint8_t> bytes;
    bytes.reserve(file_size);

    // BITMAPFILEHEADER (14 bytes)
    bytes.push_back('B');
    bytes.push_back('M');
    push_u32_le(bytes, file_size);
    push_u16_le(bytes, 0);
    push_u16_le(bytes, 0);
    push_u32_le(bytes, pixel_offset);

    // BITMAPINFOHEADER (40 bytes)
    push_u32_le(bytes, 40U);
    push_i32_le(bytes, width);
    push_i32_le(bytes, height);
    push_u16_le(bytes, 1U);
    push_u16_le(bytes, bpp);
    push_u32_le(bytes, compression);
    push_u32_le(bytes, static_cast<std::uint32_t>(pixel_rows_bytes.size()));
    push_i32_le(bytes, 2835);
    push_i32_le(bytes, 2835);
    push_u32_le(bytes, static_cast<std::uint32_t>(palette.size()));
    push_u32_le(bytes, 0U);

    // BGRA palette
    for (const auto& c : palette) {
        bytes.push_back(c.b);
        bytes.push_back(c.g);
        bytes.push_back(c.r);
        bytes.push_back(0U);
    }

    bytes.insert(bytes.end(), pixel_rows_bytes.begin(), pixel_rows_bytes.end());
    return bytes;
}

}  // namespace

TEST_CASE("BmpLoader decodes 1bpp bottom-up BMP with 4-byte row padding") {
    const std::vector<smashset::Color32> pal{
        {0, 0, 0, 255},
        {255, 255, 255, 255},
    };
    // 3x2 pixels -> stride is 4 bytes per row.
    // Bottom-up: row 0 in file is y=1 -> bits 010 (0x40), row 1 in file is y=0 -> bits 101 (0xA0)
    const std::vector<std::uint8_t> rows{
        0x40, 0x00, 0x00, 0x00,
        0xA0, 0x00, 0x00, 0x00,
    };
    const auto raw = build_synthetic_bmp(3, 2, 1, pal, rows);
    const auto res = smashset::load_bmp_from_bytes(raw);
    REQUIRE(res.ok());
    const auto& img = res.value();
    CHECK(img.width == 3);
    CHECK(img.height == 2);
    CHECK(img.bpp == 1);
    REQUIRE(img.indices.size() == 6U);
    // y=0: [1, 0, 1]
    CHECK(img.indices[0] == 1);
    CHECK(img.indices[1] == 0);
    CHECK(img.indices[2] == 1);
    // y=1: [0, 1, 0]
    CHECK(img.indices[3] == 0);
    CHECK(img.indices[4] == 1);
    CHECK(img.indices[5] == 0);
}

TEST_CASE("BmpLoader decodes 4bpp top-down BMP with unaligned width") {
    std::vector<smashset::Color32> pal(16, smashset::Color32{0, 0, 0, 255});
    pal[2] = smashset::Color32{10, 20, 30, 255};
    pal[9] = smashset::Color32{200, 150, 100, 255};

    // 3x2 top-down (height = -2) -> 4-byte stride
    const std::vector<std::uint8_t> rows{
        0x29, 0x20, 0x00, 0x00,  // y=0: [2, 9, 2]
        0x92, 0x90, 0x00, 0x00,  // y=1: [9, 2, 9]
    };
    const auto raw = build_synthetic_bmp(3, -2, 4, pal, rows);
    const auto res = smashset::load_bmp_from_bytes(raw);
    REQUIRE(res.ok());
    const auto& img = res.value();
    CHECK(img.width == 3);
    CHECK(img.height == 2);
    CHECK(img.indices[0] == 2);
    CHECK(img.indices[1] == 9);
    CHECK(img.indices[2] == 2);
    CHECK(img.pixels[1] == pal[9]);
    CHECK(img.indices[3] == 9);
    CHECK(img.indices[4] == 2);
    CHECK(img.indices[5] == 9);
}

TEST_CASE("BmpLoader decodes 8bpp unaligned width (5x2) bottom-up BMP") {
    std::vector<smashset::Color32> pal(256, smashset::Color32{0, 0, 0, 255});
    pal[5] = smashset::Color32{11, 22, 33, 255};
    pal[250] = smashset::Color32{44, 55, 66, 255};

    // width=5 -> 8-byte stride (3 bytes padding per row)
    const std::vector<std::uint8_t> rows{
        250, 0, 0, 0, 5, 0xFF, 0xFF, 0xFF,  // y=1
        5,   0, 0, 0, 250, 0xAA, 0xBB, 0xCC,  // y=0
    };
    const auto raw = build_synthetic_bmp(5, 2, 8, pal, rows);
    const auto res = smashset::load_bmp_from_bytes(raw);
    REQUIRE(res.ok());
    const auto& img = res.value();
    CHECK(img.indices[0] == 5);
    CHECK(img.indices[4] == 250);
    CHECK(img.indices[5] == 250);
    CHECK(img.indices[9] == 5);
    CHECK(img.pixels[0] == pal[5]);
    CHECK(img.pixels[4] == pal[250]);
}

TEST_CASE("BmpLoader decodes 24bpp BGR BMP") {
    // 1x2 bottom-up 24bpp -> 4-byte stride (3 bytes + 1 padding byte)
    const std::vector<std::uint8_t> rows{
        0x10, 0x20, 0x30, 0x00,  // y=1: RGB(0x30, 0x20, 0x10)
        0xAA, 0xBB, 0xCC, 0x00,  // y=0: RGB(0xCC, 0xBB, 0xAA)
    };
    const auto raw = build_synthetic_bmp(1, 2, 24, {}, rows);
    const auto res = smashset::load_bmp_from_bytes(raw);
    REQUIRE(res.ok());
    const auto& img = res.value();
    CHECK(img.indices.empty());
    CHECK((img.pixels[0] == smashset::Color32{0xCC, 0xBB, 0xAA, 255}));
    CHECK((img.pixels[1] == smashset::Color32{0x30, 0x20, 0x10, 255}));
}

TEST_CASE("BmpLoader rejects malformed or unsupported BMP data") {
    const std::vector<std::uint8_t> too_small(10, 0);
    CHECK(!smashset::load_bmp_from_bytes(too_small).ok());

    const std::vector<smashset::Color32> pal(256);
    std::vector<std::uint8_t> rle_bmp = build_synthetic_bmp(2, 2, 8, pal, {0, 0, 0, 0, 0, 0, 0, 0}, 1);
    CHECK(!smashset::load_bmp_from_bytes(rle_bmp).ok());

    auto bad_magic = build_synthetic_bmp(1, 1, 24, {}, {0, 0, 0, 0});
    bad_magic[0] = 'X';
    CHECK(!smashset::load_bmp_from_bytes(bad_magic).ok());

    auto truncated = build_synthetic_bmp(2, 2, 8, pal, {0, 0, 0, 0, 0, 0, 0, 0});
    truncated.pop_back();
    CHECK(!smashset::load_bmp_from_bytes(truncated).ok());
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("BmpLoader decodes all local _original_gamefiles BMPs when present") {
    const std::filesystem::path bmp_dir =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "Data" / "BMP";
    if (!std::filesystem::exists(bmp_dir)) {
        std::cout << "  [SKIP] _original_gamefiles/Data/BMP not present.\n";
        return;
    }

    std::size_t decoded_count = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(bmp_dir)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        const std::string ext = entry.path().extension().string();
        if (ext != ".bmp" && ext != ".BMP") {
            continue;
        }

        const auto res = smashset::load_bmp_from_file(entry.path());
        if (!res.ok()) {
            std::cerr << "  Failed BMP: " << entry.path().string() << " -> " << res.error() << '\n';
        }
        REQUIRE(res.ok());
        CHECK(res.value().width > 0);
        CHECK(res.value().height > 0);
        CHECK(res.value().pixels.size() ==
              static_cast<std::size_t>(res.value().width * res.value().height));
        ++decoded_count;
    }

    std::cout << "  Decoded " << decoded_count << " original BMP files.\n";
    CHECK(decoded_count >= 1U);
}
#endif
