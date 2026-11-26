#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

#include "core/types.hpp"

namespace smashset {

inline constexpr std::size_t kRankingModeCount = 4;
inline constexpr std::size_t kRankingEntryByteSize = 45;
inline constexpr std::size_t kRankingByteSize = kRankingModeCount * kRankingEntryByteSize;
inline constexpr std::int32_t kDefaultRankingVersion = 15;

/// Per-mode clear state and best records (45 bytes in Save/Ranking.sav).
struct ModeRanking {
    std::int32_t version = kDefaultRankingVersion;
    bool cleared = false;
    std::int32_t max_stage = 0;
    std::int32_t max_score = 0;
    std::int32_t max_speed = 0;

    bool operator==(const ModeRanking&) const = default;
};

/// Single-player mode progression and records from Save/Ranking.sav (180 bytes).
struct RankingData {
    ModeRanking trial;
    ModeRanking speed;
    ModeRanking panic;
    ModeRanking gun;

    bool operator==(const RankingData&) const = default;
};

[[nodiscard]] RankingData default_ranking_data() noexcept;
[[nodiscard]] Result<RankingData> parse_ranking_data(std::span<const std::uint8_t> bytes);
[[nodiscard]] Result<RankingData> load_ranking_data_from_file(const std::filesystem::path& path);

}  // namespace smashset
