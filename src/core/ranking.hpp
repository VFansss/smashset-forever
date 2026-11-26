#pragma once

#include <array>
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
    std::array<std::int32_t, 3> top_stages{0, 0, 0};
    std::array<std::int32_t, 3> top_scores{0, 0, 0};
    std::array<std::int32_t, 3> top_speeds{0, 0, 0};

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

/// Inserts stage, score, and speed into descending top-3 slots (matching 0x0040be27).
void record_mode_ranking(ModeRanking& mode,
                         std::int32_t stage,
                         std::int32_t score,
                         std::int32_t speed,
                         bool mark_cleared) noexcept;

/// Computes the 45-byte entry checksum verified from SmashSet.exe (0x0040c0e2).
[[nodiscard]] std::int32_t compute_mode_ranking_checksum(const ModeRanking& mode) noexcept;

[[nodiscard]] Result<RankingData> parse_ranking_data(std::span<const std::uint8_t> bytes);
[[nodiscard]] std::array<std::uint8_t, kRankingByteSize> serialize_ranking_data(
    const RankingData& data) noexcept;
[[nodiscard]] Result<RankingData> load_ranking_data_from_file(const std::filesystem::path& path);
[[nodiscard]] Result<bool> save_ranking_data_to_file(const std::filesystem::path& path,
                                                     const RankingData& data);

}  // namespace smashset
