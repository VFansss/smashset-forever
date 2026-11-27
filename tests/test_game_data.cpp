#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>

#include "core/game_data.hpp"
#include "test_harness.hpp"

TEST_CASE("GameData defaults match SmashSet specification and round-trip cleanly") {
    const smashset::GameData defaults = smashset::default_game_data();
    CHECK(defaults.version == 15);
    CHECK(defaults.play_time_frames == 0);
    CHECK(defaults.bgm_enabled == true);
    CHECK(defaults.display_flags == 0);
    CHECK(!defaults.is_simple_mode());

    const auto bytes = smashset::serialize_game_data(defaults);
    CHECK(bytes.size() == smashset::kGameDataByteSize);

    const auto parsed = smashset::parse_game_data(bytes);
    REQUIRE(parsed.ok());
    CHECK(parsed.value() == defaults);
}

TEST_CASE("GameData clamps out-of-range display_flags and detects simple mode") {
    smashset::GameData simple = smashset::default_game_data();
    simple.display_flags = 2;
    simple.bgm_enabled = false;
    CHECK(simple.is_simple_mode());

    const auto simple_bytes = smashset::serialize_game_data(simple);
    const auto parsed_simple = smashset::parse_game_data(simple_bytes);
    REQUIRE(parsed_simple.ok());
    CHECK(parsed_simple.value() == simple);
    CHECK(parsed_simple.value().is_simple_mode());

    smashset::GameData bad_flags = smashset::default_game_data();
    bad_flags.display_flags = 4;
    const auto parsed_clamped = smashset::parse_game_data(smashset::serialize_game_data(bad_flags));
    REQUIRE(parsed_clamped.ok());
    CHECK(parsed_clamped.value().display_flags == 0);

    bad_flags.display_flags = -1;
    const auto parsed_neg = smashset::parse_game_data(smashset::serialize_game_data(bad_flags));
    REQUIRE(parsed_neg.ok());
    CHECK(parsed_neg.value().display_flags == 0);
}

TEST_CASE("GameData rejects invalid byte sizes") {
    const std::vector<std::uint8_t> too_short(12, 0U);
    const std::vector<std::uint8_t> too_long(14, 0U);
    CHECK(!smashset::parse_game_data(too_short).ok());
    CHECK(!smashset::parse_game_data(too_long).ok());
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("GameData parses local _original_gamefiles Save/GameData.sav when present") {
    const std::filesystem::path sav_path =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "Save" / "GameData.sav";
    if (!std::filesystem::exists(sav_path)) {
        std::cout << "  [SKIP] _original_gamefiles/Save/GameData.sav not present.\n";
        return;
    }

    const auto res = smashset::load_game_data_from_file(sav_path);
    REQUIRE(res.ok());
    CHECK(res.value().version == 15);
}
#endif
