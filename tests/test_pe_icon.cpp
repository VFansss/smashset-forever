#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <vector>

#include "core/pe_icon.hpp"
#include "test_harness.hpp"

namespace {

void write_u16(std::vector<std::uint8_t>& buf, std::size_t off, std::uint16_t v) {
    buf[off] = static_cast<std::uint8_t>(v & 0xFFU);
    buf[off + 1U] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
}

void write_u32(std::vector<std::uint8_t>& buf, std::size_t off, std::uint32_t v) {
    buf[off] = static_cast<std::uint8_t>(v & 0xFFU);
    buf[off + 1U] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
    buf[off + 2U] = static_cast<std::uint8_t>((v >> 16U) & 0xFFU);
    buf[off + 3U] = static_cast<std::uint8_t>((v >> 24U) & 0xFFU);
}

[[nodiscard]] std::vector<std::uint8_t> build_synthetic_pe32_with_icon(std::int32_t w,
                                                                       std::int32_t h) {
    constexpr std::uint32_t kPeOff = 0x80U;
    constexpr std::uint16_t kOptSize = 224U;
    constexpr std::uint32_t kRsrcRva = 0x1000U;
    constexpr std::uint32_t kRsrcRaw = 0x200U;
    constexpr std::uint32_t kRsrcSize = 0x800U;

    std::vector<std::uint8_t> pe(kRsrcRaw + kRsrcSize, 0U);
    pe[0] = 'M';
    pe[1] = 'Z';
    write_u32(pe, 0x3CU, kPeOff);
    pe[kPeOff + 0U] = 'P';
    pe[kPeOff + 1U] = 'E';
    write_u16(pe, kPeOff + 4U, 0x014CU);
    write_u16(pe, kPeOff + 6U, 1U);
    write_u16(pe, kPeOff + 20U, kOptSize);

    const std::size_t opt_off = kPeOff + 24U;
    write_u16(pe, opt_off, 0x010BU);
    write_u32(pe, opt_off + 28U, 0x00400000U);
    write_u32(pe, opt_off + 92U, 16U);
    write_u32(pe, opt_off + 96U + 16U, kRsrcRva);
    write_u32(pe, opt_off + 96U + 20U, kRsrcSize);

    const std::size_t sec_off = opt_off + kOptSize;
    std::memcpy(pe.data() + sec_off, ".rsrc", 5U);
    write_u32(pe, sec_off + 8U, kRsrcSize);
    write_u32(pe, sec_off + 12U, kRsrcRva);
    write_u32(pe, sec_off + 16U, kRsrcSize);
    write_u32(pe, sec_off + 20U, kRsrcRaw);

    const auto rva = [&](std::size_t rel) {
        return static_cast<std::uint32_t>(kRsrcRva + rel);
    };
    const auto r_write16 = [&](std::size_t rel, std::uint16_t v) { write_u16(pe, kRsrcRaw + rel, v); };
    const auto r_write32 = [&](std::size_t rel, std::uint32_t v) { write_u32(pe, kRsrcRaw + rel, v); };

    // Layout inside .rsrc:
    // 0x000: Root dir (2 ID entries: RT_ICON=3 -> 0x020, RT_GROUP_ICON=14 -> 0x040)
    // 0x020: Type 3 dir (1 ID entry: id=1 -> 0x060)
    // 0x040: Type 14 dir (1 ID entry: id=100 -> 0x080)
    // 0x060: Icon 1 lang dir (1 entry: lang=1033 -> leaf 0x0A0)
    // 0x080: Group 100 lang dir (1 entry: lang=1033 -> leaf 0x0B0)
    // 0x0A0: DataEntry -> 0x100 (DIB)
    // 0x0B0: DataEntry -> 0x0D0 (GRPICONDIR)
    r_write16(0x000 + 14U, 2U);
    r_write32(0x000 + 16U, 3U);
    r_write32(0x000 + 20U, 0x80000020U);
    r_write32(0x000 + 24U, 14U);
    r_write32(0x000 + 28U, 0x80000040U);

    r_write16(0x020 + 14U, 1U);
    r_write32(0x020 + 16U, 1U);
    r_write32(0x020 + 20U, 0x80000060U);

    r_write16(0x040 + 14U, 1U);
    r_write32(0x040 + 16U, 100U);
    r_write32(0x040 + 20U, 0x80000080U);

    r_write16(0x060 + 14U, 1U);
    r_write32(0x060 + 16U, 1033U);
    r_write32(0x060 + 20U, 0x0A0U);

    r_write16(0x080 + 14U, 1U);
    r_write32(0x080 + 16U, 1033U);
    r_write32(0x080 + 20U, 0x0B0U);

    const std::size_t dib_rel = 0x100U;
    const std::size_t xor_stride = static_cast<std::size_t>(w) * 4U;
    const std::size_t and_stride = ((static_cast<std::size_t>(w) + 31U) / 32U) * 4U;
    const std::size_t dib_size =
        40U + (xor_stride + and_stride) * static_cast<std::size_t>(h);

    r_write32(0x0A0U, rva(dib_rel));
    r_write32(0x0A0U + 4U, static_cast<std::uint32_t>(dib_size));

    r_write32(0x0B0U, rva(0x0D0U));
    r_write32(0x0B0U + 4U, 20U);

    // GRPICONDIR (6 bytes) + 1 GRPICONDIRENTRY (14 bytes)
    r_write16(0x0D0U, 0U);
    r_write16(0x0D2U, 1U);
    r_write16(0x0D4U, 1U);
    pe[kRsrcRaw + 0x0D6U] = static_cast<std::uint8_t>(w);
    pe[kRsrcRaw + 0x0D7U] = static_cast<std::uint8_t>(h);
    r_write16(0x0D6U + 4U, 1U);
    r_write16(0x0D6U + 6U, 32U);
    r_write32(0x0D6U + 8U, static_cast<std::uint32_t>(dib_size));
    r_write16(0x0D6U + 12U, 1U);

    // 32bpp DIB with top-down check (bottom-up 2 * h height) and distinct pixel colors
    r_write32(dib_rel + 0U, 40U);
    r_write32(dib_rel + 4U, static_cast<std::uint32_t>(w));
    r_write32(dib_rel + 8U, static_cast<std::uint32_t>(h * 2));
    r_write16(dib_rel + 12U, 1U);
    r_write16(dib_rel + 14U, 32U);

    // Bottom row in DIB (y = 0, top row in icon after flip -> row h-1 in file): bright red opaque
    const std::size_t top_icon_file_row = dib_rel + 40U + static_cast<std::size_t>(h - 1) * xor_stride;
    pe[kRsrcRaw + top_icon_file_row + 0U] = 0x11U;  // B
    pe[kRsrcRaw + top_icon_file_row + 1U] = 0x22U;  // G
    pe[kRsrcRaw + top_icon_file_row + 2U] = 0xFFU;  // R
    pe[kRsrcRaw + top_icon_file_row + 3U] = 0xFFU;  // A

    // Top row in DIB (y = h - 1, bottom row in icon): transparent (A = 0)
    const std::size_t bot_icon_file_row = dib_rel + 40U;
    pe[kRsrcRaw + bot_icon_file_row + 3U] = 0x00U;

    return pe;
}

}  // namespace

TEST_CASE("PE icon extractor decodes synthetic PE32 RT_GROUP_ICON + RT_ICON cleanly") {
    const auto pe = build_synthetic_pe32_with_icon(4, 4);
    const auto icon = smashset::extract_pe_icon_from_bytes(pe);
    REQUIRE(icon.ok());
    REQUIRE(icon.value().valid());
    CHECK(icon.value().width == 4);
    CHECK(icon.value().height == 4);

    // Top-left pixel (0, 0) was written to bottom DIB scanline.
    const auto tl = icon.value().pixels[0];
    CHECK(tl.r == 0xFFU);
    CHECK(tl.g == 0x22U);
    CHECK(tl.b == 0x11U);
    CHECK(tl.a == 0xFFU);

    // Bottom-left pixel (0, 3) stays transparent.
    const auto bl = icon.value().pixels[3U * 4U];
    CHECK(bl.a == 0x00U);
}

TEST_CASE("PE icon extractor rejects invalid buffers without crashing") {
    CHECK(!smashset::extract_pe_icon_from_bytes({}).ok());
    const std::vector<std::uint8_t> junk(128U, 0xFFU);
    CHECK(!smashset::extract_pe_icon_from_bytes(junk).ok());
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("PE icon extractor extracts 32x32 icon from local SmashSet.exe when present") {
    const std::filesystem::path exe_path =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "SmashSet.exe";
    if (!std::filesystem::exists(exe_path)) {
        std::cout << "  [SKIP] _original_gamefiles/SmashSet.exe not present.\n";
        return;
    }

    const auto icon = smashset::extract_pe_icon_from_file(exe_path);
    REQUIRE(icon.ok());
    REQUIRE(icon.value().valid());
    CHECK(icon.value().width == 32);
    CHECK(icon.value().height == 32);
}
#endif
