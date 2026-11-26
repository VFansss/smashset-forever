#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>

#include "core/stage_patterns.hpp"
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

void write_i32(std::vector<std::uint8_t>& buf, std::size_t off, std::int32_t v) {
    write_u32(buf, off, static_cast<std::uint32_t>(v));
}

[[nodiscard]] std::vector<std::uint8_t> make_synthetic_pe32_with_patterns() {
    constexpr std::size_t kPeOffset = 0x80U;
    constexpr std::size_t kOptOffset = kPeOffset + 24U;
    constexpr std::size_t kOptSize = 96U;
    constexpr std::size_t kSecOffset = kOptOffset + kOptSize;
    constexpr std::uint32_t kImageBase = 0x00400000U;
    constexpr std::uint32_t kSecRva = 0x00077000U;
    constexpr std::uint32_t kSecRawPtr = 0x0200U;
    constexpr std::uint32_t kSecSize = 0x6000U;

    std::vector<std::uint8_t> pe(kSecRawPtr + kSecSize, 0U);
    pe[0] = 'M';
    pe[1] = 'Z';
    write_u32(pe, 0x3CU, static_cast<std::uint32_t>(kPeOffset));

    pe[kPeOffset] = 'P';
    pe[kPeOffset + 1U] = 'E';
    write_u16(pe, kPeOffset + 6U, 1U);
    write_u16(pe, kPeOffset + 20U, static_cast<std::uint16_t>(kOptSize));
    write_u16(pe, kOptOffset, 0x010BU);
    write_u32(pe, kOptOffset + 28U, kImageBase);

    write_u32(pe, kSecOffset + 8U, kSecSize);
    write_u32(pe, kSecOffset + 12U, kSecRva);
    write_u32(pe, kSecOffset + 16U, kSecSize);
    write_u32(pe, kSecOffset + 20U, kSecRawPtr);

    constexpr std::size_t kCells = smashset::kPatternRows * smashset::kPatternCols;
    const std::size_t floor_off = kSecRawPtr + (0x00477750U - (kImageBase + kSecRva));
    const std::size_t block_off = kSecRawPtr + (0x00479F64U - (kImageBase + kSecRva));

    for (std::size_t p = 0; p < smashset::kFloorPatternCount; ++p) {
        for (std::size_t r = 0; r < smashset::kPatternRows; ++r) {
            for (std::size_t c = 0; c < smashset::kPatternCols; ++c) {
                const std::size_t off = floor_off + (p * kCells + r * smashset::kPatternCols + c) * 4U;
                std::int32_t val = static_cast<std::int32_t>((p + r + c) % 3U);
                if (p == 0U && r == 0U && c == 0U) {
                    val = -5;  // Verify clamping to [0, 2]
                } else if (p == 0U && r == 0U && c == 1U) {
                    val = 7;
                }
                write_i32(pe, off, val);
            }
        }
    }

    for (std::size_t p = 0; p < smashset::kBlockPatternCount; ++p) {
        for (std::size_t r = 0; r < smashset::kPatternRows; ++r) {
            for (std::size_t c = 0; c < smashset::kPatternCols; ++c) {
                const std::size_t off = block_off + (p * kCells + r * smashset::kPatternCols + c) * 4U;
                std::int32_t val = static_cast<std::int32_t>((p * 2U + r + c) % 5U);
                if (p == 16U && r == 8U && c == 18U) {
                    val = 99;  // Verify clamping to [0, 9]
                }
                write_i32(pe, off, val);
            }
        }
    }

    return pe;
}

}  // namespace

TEST_CASE("default_stage_patterns produces procedural floor and 12x9 starter patterns") {
    const smashset::StagePatterns patterns = smashset::default_stage_patterns();
    CHECK(!patterns.from_original_binary);
    CHECK(patterns.floors[1][0][0] == 1);
    CHECK(patterns.blocks[0][0][0] == 1);
    CHECK(patterns.blocks[0][8][11] == 1);
    CHECK(patterns.blocks[0][0][12] == 0);
}

TEST_CASE("load_stage_patterns_from_bytes parses 9x19 tables from PE32 .rdata and rejects bad input") {
    const std::vector<std::uint8_t> pe = make_synthetic_pe32_with_patterns();
    const smashset::StagePatterns loaded = smashset::load_stage_patterns_from_bytes(pe);
    CHECK(loaded.from_original_binary);
    CHECK(loaded.floors[0][0][0] == 0);
    CHECK(loaded.floors[0][0][1] == 2);
    CHECK(loaded.floors[5][4][7] == static_cast<std::int32_t>((5 + 4 + 7) % 3));
    CHECK(loaded.blocks[1][2][3] == static_cast<std::int32_t>((2 + 2 + 3) % 5));
    CHECK(loaded.blocks[16][8][18] == 9);

    const std::vector<std::uint8_t> truncated(128, 0U);
    const smashset::StagePatterns fallback = smashset::load_stage_patterns_from_bytes(truncated);
    CHECK(!fallback.from_original_binary);
    CHECK(fallback.blocks[0][0][0] == 1);
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("load_stage_patterns_from_file extracts patterns from local SmashSet.exe when present") {
    const std::filesystem::path exe_path =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "SmashSet.exe";
    if (!std::filesystem::exists(exe_path)) {
        std::cout << "  [SKIP] _original_gamefiles/SmashSet.exe not present.\n";
        return;
    }

    const smashset::StagePatterns loaded = smashset::load_stage_patterns_from_file(exe_path);
    CHECK(loaded.from_original_binary);
    bool any_non_zero_block = false;
    for (const auto& row : loaded.blocks[0]) {
        for (const std::int32_t cell : row) {
            if (cell > 0) {
                any_non_zero_block = true;
            }
        }
    }
    CHECK(any_non_zero_block);
}
#endif
