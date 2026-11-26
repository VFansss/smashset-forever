#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "core/palette_config.hpp"
#include "test_harness.hpp"

TEST_CASE("PaletteConfig parses Shift-JIS comments, empty lists, and duplicate weights") {
    // Include raw Shift-JIS high-bit bytes to verify unsigned-char safe trimming.
    const std::string sample =
        "\r\n// \x83\x58\x83\x65\x81\x5b\x83\x57\r\n"
        "\x81\x83NORMAL\x81\x84----\r\n"
        "#NAME      : NORMAL\r\n"
        "#BK_NORMAL : 0, 1, 2\r\n"
        "#BK_HARD   : 1\r\n"
        "#BK_BOMB   : 1\r\n"
        "#FL_NORMAL : 1, 2, 3\r\n"
        "#WALL      : 1, 3\r\n"
        "\r\n"
        "#NAME      : SHED\r\n"
        "#BK_NORMAL : 6, 6, 7\r\n"
        "#BK_HARD   :\r\n"
        "#BK_BOMB   : 1\r\n"
        "#FL_NORMAL : 5, 6\r\n"
        "#WALL      : 3, 7, 9\r\n";

    const auto res = smashset::parse_palette_config(sample);
    REQUIRE(res.ok());
    const auto& styles = res.value();
    REQUIRE(styles.size() == 2U);

    CHECK(styles[0].name == "NORMAL");
    CHECK((styles[0].bk_normal == std::vector<std::int32_t>{0, 1, 2}));
    CHECK((styles[0].bk_hard == std::vector<std::int32_t>{1}));
    CHECK((styles[0].wall == std::vector<std::int32_t>{1, 3}));

    CHECK(styles[1].name == "SHED");
    CHECK((styles[1].bk_normal == std::vector<std::int32_t>{6, 6, 7}));
    CHECK(styles[1].bk_hard.empty());
    CHECK((styles[1].wall == std::vector<std::int32_t>{3, 7, 9}));
}

TEST_CASE("PaletteConfig rejects malformed inputs") {
    CHECK(!smashset::parse_palette_config("").ok());
    CHECK(!smashset::parse_palette_config("#BK_NORMAL : 1, 2").ok());
    CHECK(!smashset::parse_palette_config("#NAME : TEST\n#BK_NORMAL : 1, abc").ok());
    CHECK(!smashset::parse_palette_config("#BROKEN_DIRECTIVE_NO_COLON").ok());
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("PaletteConfig parses local _original_gamefiles Data/BMP/Palette when present") {
    const std::filesystem::path pal_path =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "Data" / "BMP" /
        "Palette";
    if (!std::filesystem::exists(pal_path)) {
        std::cout << "  [SKIP] _original_gamefiles/Data/BMP/Palette not present.\n";
        return;
    }

    const auto res = smashset::load_palette_config(pal_path);
    REQUIRE(res.ok());
    const auto& styles = res.value();
    REQUIRE(styles.size() == 8U);

    const std::vector<std::string> expected_names{
        "NORMAL", "DICE", "BLOCK", "OFFICE", "SHED", "CITY", "GARDEN", "DUNGEON",
    };
    for (std::size_t i = 0; i < expected_names.size(); ++i) {
        CHECK(styles[i].name == expected_names[i]);
    }

    // OFFICE has 17 weighted entries in #BK_NORMAL.
    CHECK(styles[3].bk_normal.size() == 17U);
    // SHED has empty #BK_HARD.
    CHECK(styles[4].bk_hard.empty());
    // DUNGEON has 13 entries in #BK_NORMAL.
    CHECK(styles[7].bk_normal.size() == 13U);
}
#endif
