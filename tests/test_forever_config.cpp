#include <filesystem>
#include <system_error>

#include "core/forever_config.hpp"
#include "test_harness.hpp"

namespace {

struct TempDirGuard {
    std::filesystem::path path;

    explicit TempDirGuard(std::filesystem::path p) : path(std::move(p)) {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        std::filesystem::create_directories(path, ec);
    }

    ~TempDirGuard() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

}  // namespace

TEST_CASE("ForeverConfig defaults, serialization, and parsing round-trip cleanly") {
    smashset::ForeverConfig cfg = smashset::default_forever_config();
    CHECK(cfg.format_version == 1);
    CHECK(cfg.language == smashset::Language::English);
    CHECK(cfg.fullscreen == false);

    cfg.language = smashset::Language::Japanese;
    cfg.fullscreen = true;
    const std::string text = smashset::serialize_forever_config(cfg);
    const auto parsed = smashset::parse_forever_config(text);
    REQUIRE(parsed.ok());
    CHECK(parsed.value() == cfg);
}

TEST_CASE("ForeverConfig handles comments, whitespace, case-insensitivity, and unknown keys") {
    const std::string sample =
        "# comment line\n"
        "\n"
        "  VERSION = 2\r\n"
        "  LaNgUaGe = JA  \n"
        "  FullScreen = ON \n"
        "future_option = enabled\n";

    const auto parsed = smashset::parse_forever_config(sample);
    REQUIRE(parsed.ok());
    CHECK(parsed.value().format_version == 2);
    CHECK(parsed.value().language == smashset::Language::Japanese);
    CHECK(parsed.value().fullscreen == true);

    const auto parsed_off = smashset::parse_forever_config("fullscreen=0\n");
    REQUIRE(parsed_off.ok());
    CHECK(parsed_off.value().fullscreen == false);

    // Built-in Italian and custom external language codes round-trip cleanly.
    const auto parsed_it = smashset::parse_forever_config("language=it\n");
    REQUIRE(parsed_it.ok());
    CHECK(parsed_it.value().language == smashset::Language::Italian);
    CHECK(parsed_it.value().effective_language_code() == "it");

    const auto parsed_custom = smashset::parse_forever_config("language=fr_FR\n");
    REQUIRE(parsed_custom.ok());
    CHECK(parsed_custom.value().language == smashset::Language::Custom);
    CHECK(parsed_custom.value().effective_language_code() == "fr_fr");
    const auto reparsed_custom =
        smashset::parse_forever_config(smashset::serialize_forever_config(parsed_custom.value()));
    REQUIRE(reparsed_custom.ok());
    CHECK(reparsed_custom.value() == parsed_custom.value());

    CHECK(!smashset::parse_forever_config("missing_equals_line").ok());
    CHECK(!smashset::parse_forever_config("version=0").ok());
}

TEST_CASE("ForeverConfig file save and load round-trip cleanly") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() /
                           "smashset_forever_config_test");
    const auto cfg_path = tmp.path / "Save" / "forever.dat";

    smashset::ForeverConfig cfg;
    cfg.language = smashset::Language::Japanese;
    cfg.fullscreen = true;
    REQUIRE(smashset::save_forever_config_to_file(cfg_path, cfg).ok());

    const auto loaded = smashset::load_forever_config_from_file(cfg_path);
    REQUIRE(loaded.ok());
    CHECK(loaded.value() == cfg);
}
