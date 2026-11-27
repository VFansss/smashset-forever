#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <system_error>
#include <vector>

#include "core/key_config.hpp"
#include "test_harness.hpp"

TEST_CASE("KeyConfig defaults match SmashSet scancodes and round-trip cleanly") {
    const smashset::KeyConfig defaults = smashset::default_key_config();
    CHECK(defaults.p1.up == 0xC8U);
    CHECK(defaults.p1.down == 0xD0U);
    CHECK(defaults.p1.left == 0xCBU);
    CHECK(defaults.p1.right == 0xCDU);
    CHECK((defaults.p1.action == std::array<std::uint8_t, 4>{0x39U, 0x39U, 0x39U, 0x39U}));

    CHECK(defaults.p2.up == 0x1EU);
    CHECK(defaults.p2.down == 0x2CU);
    CHECK(defaults.p2.left == 0x4BU);
    CHECK(defaults.p2.right == 0x4DU);
    CHECK((defaults.p2.action == std::array<std::uint8_t, 4>{0x9CU, 0x9CU, 0x9CU, 0x9CU}));

    const auto bytes = smashset::serialize_key_config(defaults);
    const auto parsed = smashset::parse_key_config(bytes);
    REQUIRE(parsed.ok());
    CHECK(parsed.value() == defaults);
}

TEST_CASE("KeyConfig rejects invalid byte sizes") {
    const std::vector<std::uint8_t> too_short(15, 0U);
    const std::vector<std::uint8_t> too_long(17, 0U);
    CHECK(!smashset::parse_key_config(too_short).ok());
    CHECK(!smashset::parse_key_config(too_long).ok());
}

TEST_CASE("KeyConfig writes and reloads exact 16-byte KeyConf.sav files") {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "smashset_key_config_rw_test";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    const std::filesystem::path file = dir / "KeyConf.sav";

    smashset::KeyConfig custom = smashset::default_key_config();
    custom.p1.up = 0x11U;
    custom.p1.down = 0x1FU;
    custom.p1.action[0] = 0x20U;
    custom.p2.up = 0x17U;
    custom.p2.down = 0x25U;
    custom.p2.action[0] = 0x26U;

    REQUIRE(smashset::save_key_config_to_file(file, custom).ok());
    REQUIRE(std::filesystem::exists(file));
    CHECK(std::filesystem::file_size(file) == smashset::kKeyConfigByteSize);

    const auto reloaded = smashset::load_key_config_from_file(file);
    REQUIRE(reloaded.ok());
    CHECK(reloaded.value() == custom);

    std::filesystem::remove_all(dir, ec);
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("KeyConfig parses local _original_gamefiles Save/KeyConf.sav when present") {
    const std::filesystem::path sav_path =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "Save" / "KeyConf.sav";
    if (!std::filesystem::exists(sav_path)) {
        std::cout << "  [SKIP] _original_gamefiles/Save/KeyConf.sav not present.\n";
        return;
    }

    const auto res = smashset::load_key_config_from_file(sav_path);
    REQUIRE(res.ok());
    CHECK(res.value().p1.up != 0U);
    CHECK(res.value().p1.down != 0U);
    CHECK(res.value().p1.action[0] != 0U);
    CHECK(res.value().p2.up != 0U);
    CHECK(res.value().p2.down != 0U);
    CHECK(res.value().p2.action[0] != 0U);
    const auto reserialized = smashset::serialize_key_config(res.value());
    const auto reparsed = smashset::parse_key_config(reserialized);
    REQUIRE(reparsed.ok());
    CHECK(reparsed.value() == res.value());
}
#endif
