#include "core/stage_patterns.hpp"

#include <algorithm>
#include <optional>
#include <vector>

#include "core/binary_io.hpp"

namespace smashset {

namespace {

constexpr std::uint32_t kFloorPatternsVa = 0x00477750U;
constexpr std::uint32_t kBlockPatternsVa = 0x00479F64U;

struct PeSection {
    std::uint64_t virtual_start = 0;
    std::uint64_t virtual_span = 0;
    std::uint32_t raw_offset = 0;
    std::uint32_t raw_size = 0;
};

[[nodiscard]] std::optional<std::vector<PeSection>> parse_pe32_sections(
    std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.size() < 0x40U || bytes[0] != 'M' || bytes[1] != 'Z') {
        return std::nullopt;
    }

    const std::uint32_t pe_offset = detail::read_le_u32(bytes, 0x3CU);
    if (pe_offset > bytes.size() || bytes.size() - pe_offset < 24U) {
        return std::nullopt;
    }
    if (bytes[pe_offset] != 'P' || bytes[pe_offset + 1U] != 'E' || bytes[pe_offset + 2U] != 0 ||
        bytes[pe_offset + 3U] != 0) {
        return std::nullopt;
    }

    const std::uint16_t num_sections = detail::read_le_u16(bytes, pe_offset + 6U);
    const std::uint16_t opt_header_size = detail::read_le_u16(bytes, pe_offset + 20U);
    const std::size_t opt_offset = static_cast<std::size_t>(pe_offset) + 24U;
    if (opt_header_size < 32U || opt_offset + opt_header_size > bytes.size()) {
        return std::nullopt;
    }
    if (detail::read_le_u16(bytes, opt_offset) != 0x010BU) {
        return std::nullopt;
    }

    const std::uint32_t image_base = detail::read_le_u32(bytes, opt_offset + 28U);
    const std::size_t sec_table_offset = opt_offset + opt_header_size;
    const std::size_t needed_bytes = static_cast<std::size_t>(num_sections) * 40U;
    if (sec_table_offset > bytes.size() || bytes.size() - sec_table_offset < needed_bytes) {
        return std::nullopt;
    }

    std::vector<PeSection> sections;
    sections.reserve(num_sections);
    for (std::uint16_t i = 0; i < num_sections; ++i) {
        const std::size_t entry = sec_table_offset + static_cast<std::size_t>(i) * 40U;
        const std::uint32_t v_size = detail::read_le_u32(bytes, entry + 8U);
        const std::uint32_t v_addr = detail::read_le_u32(bytes, entry + 12U);
        const std::uint32_t raw_size = detail::read_le_u32(bytes, entry + 16U);
        const std::uint32_t raw_ptr = detail::read_le_u32(bytes, entry + 20U);
        sections.push_back(PeSection{
            static_cast<std::uint64_t>(image_base) + v_addr,
            std::max(v_size, raw_size),
            raw_ptr,
            raw_size,
        });
    }
    return sections;
}

[[nodiscard]] std::optional<std::size_t> va_to_file_offset(
    std::span<const std::uint8_t> bytes,
    const std::vector<PeSection>& sections,
    std::uint32_t va,
    std::size_t byte_len) noexcept {
    const auto va64 = static_cast<std::uint64_t>(va);
    for (const auto& sec : sections) {
        if (va64 < sec.virtual_start || va64 >= sec.virtual_start + sec.virtual_span) {
            continue;
        }
        const std::uint64_t rel = va64 - sec.virtual_start;
        if (rel >= sec.raw_size || sec.raw_size - rel < byte_len) {
            return std::nullopt;
        }
        const std::uint64_t file_off = static_cast<std::uint64_t>(sec.raw_offset) + rel;
        if (file_off > bytes.size() || bytes.size() - file_off < byte_len) {
            return std::nullopt;
        }
        return static_cast<std::size_t>(file_off);
    }
    return std::nullopt;
}

template <std::size_t N>
bool read_pattern_array(std::span<const std::uint8_t> bytes,
                        const std::vector<PeSection>& sections,
                        std::uint32_t va,
                        std::int32_t max_val,
                        std::array<PatternGrid, N>& out) noexcept {
    constexpr std::size_t kGridCells = kPatternRows * kPatternCols;
    constexpr std::size_t kTotalBytes = N * kGridCells * 4U;
    const auto base_off = va_to_file_offset(bytes, sections, va, kTotalBytes);
    if (!base_off.has_value()) {
        return false;
    }

    for (std::size_t p = 0; p < N; ++p) {
        for (std::size_t r = 0; r < kPatternRows; ++r) {
            for (std::size_t c = 0; c < kPatternCols; ++c) {
                const std::size_t off =
                    *base_off + (p * kGridCells + r * kPatternCols + c) * 4U;
                const std::int32_t raw = detail::read_le_i32(bytes, off);
                out[p][r][c] = std::clamp<std::int32_t>(raw, 0, max_val);
            }
        }
    }
    return true;
}

}  // namespace

StagePatterns default_stage_patterns() noexcept {
    StagePatterns patterns;

    // 15 clean procedural floor patterns with values in [0, 2].
    for (std::size_t p = 0; p < kFloorPatternCount; ++p) {
        for (std::size_t r = 0; r < kPatternRows; ++r) {
            for (std::size_t c = 0; c < kPatternCols; ++c) {
                std::int32_t v = 0;
                switch (p % 5U) {
                    case 0U: v = 0; break;
                    case 1U: v = 1; break;
                    case 2U: v = static_cast<std::int32_t>((r + c) % 2U); break;
                    case 3U: v = (r == 0U || r == 8U || c == 0U || c == 18U) ? 2 : 0; break;
                    default: v = static_cast<std::int32_t>((r * 3U + c + p) % 3U); break;
                }
                patterns.floors[p][r][c] = v;
            }
        }
    }

    // 17 procedural block layout patterns; pattern 0 matches the classic 12x9 single layer.
    for (std::size_t p = 0; p < kBlockPatternCount; ++p) {
        for (std::size_t r = 0; r < kPatternRows; ++r) {
            for (std::size_t c = 0; c < kPatternCols; ++c) {
                std::int32_t h = 0;
                if (p == 0U) {
                    h = (c < 12U) ? 1 : 0;
                } else if (c < 12U) {
                    switch (p % 6U) {
                        case 1U: h = (c < 3U) ? 2 : 1; break;
                        case 2U: h = (r == 0U || r == 8U) ? 2 : 1; break;
                        case 3U: h = ((r + c) % 2U == 0U) ? 2 : 1; break;
                        case 4U: h = (c == 0U || c == 11U) ? 3 : 1; break;
                        case 5U: h = static_cast<std::int32_t>((c % 3U) + 1U); break;
                        default: h = (r >= 2U && r <= 6U && c >= 2U && c <= 9U) ? 2 : 1; break;
                    }
                }
                patterns.blocks[p][r][c] = h;
            }
        }
    }

    patterns.from_original_binary = false;
    return patterns;
}

StagePatterns load_stage_patterns_from_bytes(std::span<const std::uint8_t> pe_bytes) noexcept {
    StagePatterns out = default_stage_patterns();
    const auto sections = parse_pe32_sections(pe_bytes);
    if (!sections.has_value()) {
        return out;
    }

    std::array<PatternGrid, kFloorPatternCount> loaded_floors{};
    std::array<PatternGrid, kBlockPatternCount> loaded_blocks{};
    if (!read_pattern_array(pe_bytes, *sections, kFloorPatternsVa, 2, loaded_floors) ||
        !read_pattern_array(pe_bytes, *sections, kBlockPatternsVa, 9, loaded_blocks)) {
        return out;
    }

    out.floors = loaded_floors;
    out.blocks = loaded_blocks;
    out.from_original_binary = true;
    return out;
}

StagePatterns load_stage_patterns_from_file(const std::filesystem::path& exe_path) {
    auto bytes = detail::read_binary_file(exe_path, "SmashSet executable");
    if (!bytes.ok()) {
        return default_stage_patterns();
    }
    return load_stage_patterns_from_bytes(bytes.value());
}

}  // namespace smashset
