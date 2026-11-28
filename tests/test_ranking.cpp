#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

#include "core/ranking.hpp"
#include "test_harness.hpp"

namespace {

[[nodiscard]] std::int32_t read_i32(const std::vector<std::uint8_t>& buf, std::size_t off) {
    const std::uint32_t b0 = buf[off];
    const std::uint32_t b1 = buf[off + 1U];
    const std::uint32_t b2 = buf[off + 2U];
    const std::uint32_t b3 = buf[off + 3U];
    return static_cast<std::int32_t>(b0 | (b1 << 8U) | (b2 << 16U) | (b3 << 24U));
}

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

TEST_CASE("ModeRanking records descending top-3 entries, latches cleared, and computes checksum") {
    smashset::ModeRanking mode{};
    CHECK(smashset::compute_mode_ranking_checksum(mode) == 225);

    smashset::record_mode_ranking(mode, 10, 50000, 2100, false);
    smashset::record_mode_ranking(mode, 30, 120000, 3500, true);
    smashset::record_mode_ranking(mode, 20, 80000, 1900, false);
    CHECK(mode.top_stages == (std::array<std::int32_t, 3>{30, 20, 10}));
    CHECK(mode.top_scores == (std::array<std::int32_t, 3>{120000, 80000, 50000}));
    CHECK(mode.top_speeds == (std::array<std::int32_t, 3>{3500, 2100, 1900}));
    CHECK(mode.max_stage == 30);
    CHECK(mode.max_score == 120000);
    CHECK(mode.max_speed == 3500);
    CHECK(mode.cleared == true);

    smashset::record_mode_ranking(mode, 5, 1000, 1500, false);
    CHECK(mode.cleared == true);
    CHECK(mode.top_stages == (std::array<std::int32_t, 3>{30, 20, 10}));

    smashset::RankingData data = smashset::default_ranking_data();
    data.trial = mode;
    const auto bytes = smashset::serialize_ranking_data(data);
    CHECK(read_i32(std::vector<std::uint8_t>(bytes.begin(), bytes.end()), 41U) ==
          smashset::compute_mode_ranking_checksum(mode));

    const auto parsed = smashset::parse_ranking_data(bytes);
    REQUIRE(parsed.ok());
    CHECK(parsed.value() == data);

    const std::filesystem::path temp_dir =
        std::filesystem::temp_directory_path() / "smashset_test_ranking_roundtrip";
    std::error_code ec;
    std::filesystem::remove_all(temp_dir, ec);
    const std::filesystem::path sav_file = temp_dir / "Ranking.sav";
    const auto save_res = smashset::save_ranking_data_to_file(sav_file, data);
    REQUIRE(save_res.ok());
    const auto reload_res = smashset::load_ranking_data_from_file(sav_file);
    REQUIRE(reload_res.ok());
    CHECK(reload_res.value() == data);
    std::filesystem::remove_all(temp_dir, ec);
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("RankingData parses local _original_gamefiles Save/Ranking.sav when present") {
    const std::filesystem::path sav_path =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "Save" / "Ranking.sav";
    if (!std::filesystem::exists(sav_path)) {
        std::cout << "  [SKIP] _original_gamefiles/Save/Ranking.sav not present.\n";
        return;
    }

    std::ifstream in(sav_path, std::ios::binary);
    REQUIRE(in.good());
    std::vector<std::uint8_t> raw(
        (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    REQUIRE(raw.size() == smashset::kRankingByteSize);

    const auto res = smashset::parse_ranking_data(raw);
    REQUIRE(res.ok());
    CHECK(res.value().trial.version == 15);
    CHECK(res.value().gun.version == 15);
    CHECK(smashset::compute_mode_ranking_checksum(res.value().trial) == read_i32(raw, 41U));
    CHECK(smashset::compute_mode_ranking_checksum(res.value().speed) == read_i32(raw, 86U));
    CHECK(smashset::compute_mode_ranking_checksum(res.value().panic) == read_i32(raw, 131U));
    CHECK(smashset::compute_mode_ranking_checksum(res.value().gun) == read_i32(raw, 176U));
}
#endif
