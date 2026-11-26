#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

namespace smashset {

inline constexpr std::size_t kFloorPatternCount = 15;
inline constexpr std::size_t kBlockPatternCount = 17;
inline constexpr std::size_t kPatternRows = 9;
inline constexpr std::size_t kPatternCols = 19;

/// Grid of 9 rows (y = 1..9) by 19 cols (x = 1..19), indexed [row - 1][col - 1].
using PatternGrid = std::array<std::array<std::int32_t, kPatternCols>, kPatternRows>;

/// Stage floor and block height patterns extracted from SmashSet.exe or procedural defaults.
struct StagePatterns {
    std::array<PatternGrid, kFloorPatternCount> floors{};
    std::array<PatternGrid, kBlockPatternCount> blocks{};
    bool from_original_binary = false;
};

[[nodiscard]] StagePatterns default_stage_patterns() noexcept;
[[nodiscard]] StagePatterns load_stage_patterns_from_bytes(
    std::span<const std::uint8_t> pe_bytes) noexcept;
[[nodiscard]] StagePatterns load_stage_patterns_from_file(
    const std::filesystem::path& exe_path);

}  // namespace smashset
