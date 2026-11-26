#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>

#include "core/ranking.hpp"
#include "test_harness.hpp"

namespace {

void write_i32(std::vector<std::uint8_t>& buf, std::size_t off, std::int32_t value) {
    const auto u = static_cast<std::uint32_t>(value);
    buf[off] = static_cast<std::uint8_t>(u & 0xFFU);
    buf[off + 1U] = static_cast<std::uint8_t>((u >> 8U) & 0xFFU);
    buf[off + 2U] = static_cast<std::uint8_t>((u >> 16U) & 0xFFU);
    buf[off + 3U] = static_cast<std::uint8_t>((u >> 24U) & 0xFFU);
}

void write_entry(std::vector<std::uint8_t>& buf,
                 std::size_t mode_idx,
                 bool cleared,
                 std::int32_t stage,
                 std::int32_t score,
                 std::int32_t speed) {
    const std::size_t base = mode_idx * smashset::kRankingEntryByteSize;
    write_i32(buf, base + 0U, smashset::kDefaultRankingVersion);
    buf[base + 4U] = cleared ? 1U : 0U;
    write_i32(buf, base + 5U, stage);
    write_i32(buf, base + 17U, score);
    write_i32(buf, base + 29U, speed);
    write_i32(buf, base + 41U, 0xE1);
}

}  // namespace

TEST_CASE("RankingData parses 180-byte multi-mode stats and clear flags") {
    std::vector<std::uint8_t> raw(smashset::kRankingByteSize, 0U);
    write_entry(raw, 0U, true, 30, 123456, 42);
    write_entry(raw, 1U, false, 12, 9999, 150);
    write_entry(raw, 2U, true, 20, 77777, 88);
    write_entry(raw, 3U, false, 5, 500, 10);

    const auto res = smashset::parse_ranking_data(raw);
    REQUIRE(res.ok());
    CHECK(res.value().trial.cleared == true);
    CHECK(res.value().trial.max_stage == 30);
    CHECK(res.value().trial.max_score == 123456);
    CHECK(res.value().trial.max_speed == 42);

    CHECK(res.value().speed.cleared == false);
    CHECK(res.value().speed.max_stage == 12);
    CHECK(res.value().speed.max_score == 9999);
    CHECK(res.value().speed.max_speed == 150);

    CHECK(res.value().panic.cleared == true);
    CHECK(res.value().gun.max_stage == 5);
}

TEST_CASE("RankingData rejects invalid byte sizes") {
    const std::vector<std::uint8_t> too_short(179, 0U);
    const std::vector<std::uint8_t> too_long(181, 0U);
    CHECK(!smashset::parse_ranking_data(too_short).ok());
    CHECK(!smashset::parse_ranking_data(too_long).ok());
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("RankingData parses local _original_gamefiles Save/Ranking.sav when present") {
    const std::filesystem::path sav_path =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "Save" / "Ranking.sav";
    if (!std::filesystem::exists(sav_path)) {
        std::cout << "  [SKIP] _original_gamefiles/Save/Ranking.sav not present.\n";
        return;
    }

    const auto res = smashset::load_ranking_data_from_file(sav_path);
    REQUIRE(res.ok());
    CHECK(res.value().trial.version == 15);
    CHECK(res.value().gun.version == 15);
}
#endif
