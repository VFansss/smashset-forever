#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include "core/asset_locator.hpp"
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

void touch_file(const std::filesystem::path& file_path) {
    std::filesystem::create_directories(file_path.parent_path());
    std::ofstream ofs(file_path, std::ios::binary);
    ofs << "dummy";
}

}  // namespace

TEST_CASE("AssetLocator resolves mixed-case relative paths and validates layout") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() /
                           "smashset_forever_asset_locator_test");

    touch_file(tmp.path / "Data" / "BMP" / "BG" / "Bg000.bmp");
    touch_file(tmp.path / "Data" / "WAVE" / "Hit1.wav");
    touch_file(tmp.path / "Data" / "MIDI" / "Title.mid");

    const smashset::AssetLocator locator(tmp.path);
    const auto resolved_slash = locator.resolve("data/bmp/bg/bg000.bmp");
    REQUIRE(resolved_slash.has_value());
    CHECK(std::filesystem::exists(*resolved_slash));

    const auto resolved_backslash = locator.resolve("DATA\\BMP\\BG\\BG000.BMP");
    REQUIRE(resolved_backslash.has_value());
    CHECK(std::filesystem::exists(*resolved_backslash));

    CHECK(!locator.resolve("data/bmp/does_not_exist.bmp").has_value());
    CHECK(!locator.resolve("../outside").has_value());

    const auto report = locator.validate_layout();
    REQUIRE(report.ok());
    CHECK(report.value().has_bmp_dir);
    CHECK(report.value().has_wave_dir);
    CHECK(report.value().has_midi_dir);
}

TEST_CASE("AssetLocator discover_data_root respects CLI > env > cwd > _original_gamefiles") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() /
                           "smashset_forever_discovery_test");

    const auto cli_root = tmp.path / "cli_root";
    const auto env_root = tmp.path / "env_root";
    const auto cwd_root = tmp.path / "cwd_root";

    std::filesystem::create_directories(cli_root / "Data" / "BMP");
    std::filesystem::create_directories(env_root / "Data" / "BMP");
    std::filesystem::create_directories(cwd_root / "_original_gamefiles" / "Data" / "BMP");

    const auto pick_cli =
        smashset::AssetLocator::discover_data_root(cli_root, env_root, cwd_root);
    REQUIRE(pick_cli.has_value());
    CHECK(*pick_cli == cli_root);

    const auto pick_env =
        smashset::AssetLocator::discover_data_root(std::nullopt, env_root, cwd_root);
    REQUIRE(pick_env.has_value());
    CHECK(*pick_env == env_root);

    const auto pick_fallback =
        smashset::AssetLocator::discover_data_root(std::nullopt, std::nullopt, cwd_root);
    REQUIRE(pick_fallback.has_value());
    CHECK(*pick_fallback == (cwd_root / "_original_gamefiles"));
}
