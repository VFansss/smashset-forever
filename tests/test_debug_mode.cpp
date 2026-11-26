#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <vector>

#include "core/audio_events.hpp"
#include "core/debug_cheat.hpp"
#include "core/engine.hpp"
#include "core/forever_config.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "core/key_item_set.hpp"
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

[[nodiscard]] smashset::BmpImage make_solid_bmp(std::int32_t w,
                                                std::int32_t h,
                                                smashset::Color32 color) {
    smashset::BmpImage img;
    img.width = w;
    img.height = h;
    img.bpp = 8;
    img.palette.resize(256, color);
    img.pixels.assign(static_cast<std::size_t>(w * h), color);
    return img;
}

[[nodiscard]] smashset::BmpImage make_font_sheet(std::int32_t gw, std::int32_t gh) {
    return make_solid_bmp(gw * 8, gh * 12, smashset::Color32{255, 255, 255, 255});
}

[[nodiscard]] smashset::MenuAssets make_min_assets() {
    smashset::MenuAssets assets;
    assets.title_logo = make_solid_bmp(64, 32, smashset::Color32{200, 220, 240, 255});
    assets.window_bg = make_solid_bmp(64, 16, smashset::Color32{0, 166, 219, 255});
    assets.window_h = make_solid_bmp(64, 6, smashset::Color32{254, 254, 254, 255});
    assets.window_v = make_solid_bmp(6, 64, smashset::Color32{254, 254, 254, 255});
    assets.win_corner = make_solid_bmp(12, 12, smashset::Color32{254, 254, 254, 255});
    assets.bg_default = make_solid_bmp(16, 16, smashset::Color32{16, 24, 48, 255});
    assets.menu_fonts[0].load(make_font_sheet(24, 24));
    assets.menu_fonts[1].load(make_font_sheet(24, 24));
    assets.mini_font.load(make_font_sheet(8, 9));
    return assets;
}

void tap_key(smashset::Engine& engine,
             std::uint8_t dik_code,
             std::vector<smashset::AudioCommand>* collected_audio = nullptr) {
    smashset::InputState down;
    down.keys[dik_code] = true;
    engine.tick(down);
    if (collected_audio != nullptr) {
        auto cmds = engine.take_audio_commands();
        collected_audio->insert(collected_audio->end(), cmds.begin(), cmds.end());
    } else {
        (void)engine.take_audio_commands();
    }

    smashset::InputState up;
    engine.tick(up);
    if (collected_audio != nullptr) {
        auto cmds = engine.take_audio_commands();
        collected_audio->insert(collected_audio->end(), cmds.begin(), cmds.end());
    } else {
        (void)engine.take_audio_commands();
    }
}

void advance_idle(smashset::Engine& engine, int count) {
    smashset::InputState idle;
    for (int i = 0; i < count; ++i) {
        engine.tick(idle);
        (void)engine.take_audio_commands();
    }
}

void type_scancode_sequence(smashset::Engine& engine,
                            std::initializer_list<std::uint8_t> codes,
                            std::vector<smashset::AudioCommand>* audio_out = nullptr) {
    for (std::uint8_t code : codes) {
        tap_key(engine, code, audio_out);
    }
}

}  // namespace

TEST_CASE("DebugCheatDetector matches smashdebug with overlap recovery and custom sequences") {
    smashset::DebugCheatDetector detector;
    CHECK(detector.sequence_length() == 10U);

    // Extra leading 's' followed by full "smashdebug" triggers cleanly.
    const std::array<std::uint8_t, 11> with_leading_s{{
        smashset::dik::kS, smashset::dik::kS, smashset::dik::kM, smashset::dik::kA,
        smashset::dik::kS, smashset::dik::kH, smashset::dik::kD, smashset::dik::kE,
        smashset::dik::kB, smashset::dik::kU, smashset::dik::kG,
    }};
    for (std::size_t i = 0; i + 1 < with_leading_s.size(); ++i) {
        CHECK(!detector.feed_token(with_leading_s[i]));
    }
    CHECK(detector.feed_token(with_leading_s.back()));
    CHECK(detector.progress() == 0U);

    // Unrelated token resets progress.
    CHECK(!detector.feed_token(smashset::dik::kS));
    CHECK(detector.progress() == 1U);
    CHECK(!detector.feed_token(smashset::dik::kX));
    CHECK(detector.progress() == 0U);

    // Custom platform-agnostic sequence works identically (e.g., future Android sequence).
    const std::array<std::uint8_t, 4> android_seq{{0xA1U, 0xB2U, 0xC3U, 0xD4U}};
    smashset::DebugCheatDetector custom(android_seq);
    CHECK(!custom.feed_token(0xA1U));
    CHECK(!custom.feed_token(0xB2U));
    CHECK(!custom.feed_token(0xC3U));
    CHECK(custom.feed_token(0xD4U));
}

TEST_CASE("Typing smashdebug activates one-way debug mode, unlocks content, and blocks disk saves") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() /
                           "smashset_forever_debug_save_guard");
    const auto save_dir = tmp.path / "Save";
    const auto gd_path = save_dir / "GameData.sav";
    const auto ki_path = save_dir / "KeyItemSet.sav";
    const auto forever_path = save_dir / "forever.dat";

    smashset::GameData initial_gd = smashset::default_game_data();
    smashset::KeyItemSet initial_ki = smashset::default_key_item_set();
    REQUIRE(smashset::save_game_data_to_file(gd_path, initial_gd).ok());
    REQUIRE(smashset::save_key_item_set_to_file(ki_path, initial_ki).ok());

    smashset::Engine eng;
    eng.init_synthetic(make_min_assets(),
                       initial_gd,
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x12345678U,
                       smashset::Localization{},
                       initial_ki,
                       tmp.path);
    (void)eng.take_audio_commands();
    CHECK(!eng.debug_mode());

    std::vector<smashset::AudioCommand> audio;
    type_scancode_sequence(
        eng,
        {
            smashset::dik::kS, smashset::dik::kM, smashset::dik::kA, smashset::dik::kS,
            smashset::dik::kH, smashset::dik::kD, smashset::dik::kE, smashset::dik::kB,
            smashset::dik::kU, smashset::dik::kG,
        },
        &audio);

    CHECK(eng.debug_mode());
    CHECK(eng.last_action() == smashset::MenuAction::EnableDebugMode);
    CHECK(std::find(audio.begin(),
                    audio.end(),
                    smashset::AudioCommand::play_sfx(smashset::SfxId::GetKeyItem)) != audio.end());
    for (std::size_t i = 0; i < smashset::kKeyItemCount; ++i) {
        CHECK(eng.key_item_set().owned_counts[i] == smashset::kKeyItemCatalog[i].max_count);
    }

    // Cannot deactivate debug mode, and corner indicator renders without crashing.
    eng.enable_debug_mode(true);
    eng.render();

    // Wait for Title menu morph, open OPTION, toggle all settings, exit via ESC.
    advance_idle(eng, 12);
    tap_key(eng, smashset::dik::kDown);
    tap_key(eng, smashset::dik::kDown);
    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.current_cursor() == 3U);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::Option);
    tap_key(eng, smashset::dik::kReturn);  // Toggle sight
    tap_key(eng, smashset::dik::kDown);
    tap_key(eng, smashset::dik::kReturn);  // Toggle BGM
    tap_key(eng, smashset::dik::kEscape);
    CHECK(eng.current_scene() == smashset::SceneId::Title);

    // Toggle language (F2), enter PLAY, open KEY-ITEM, assign item to slot 1, exit via ESC.
    tap_key(eng, smashset::dik::kF2);
    advance_idle(eng, 12);
    tap_key(eng, smashset::dik::kReturn);  // -> PlayModeSelect
    advance_idle(eng, 12);
    // All Play modes are unlocked even with empty RankingData: confirm SPEED (index 1)!
    tap_key(eng, smashset::dik::kDown);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.last_action() == smashset::MenuAction::StartSpeedStub);

    tap_key(eng, smashset::dik::kDown);  // 2 PANIC
    tap_key(eng, smashset::dik::kDown);  // 3 GUN
    tap_key(eng, smashset::dik::kDown);  // 4 KEY-ITEM
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::KeyItem);
    tap_key(eng, smashset::dik::k1);  // Assign Barrier to slot 1 in RAM
    CHECK(eng.key_item_set().equipped_slots[0] == 0);
    tap_key(eng, smashset::dik::kEscape);

    // Disk saves MUST remain untouched in debug mode.
    const auto disk_gd = smashset::load_game_data_from_file(gd_path);
    const auto disk_ki = smashset::load_key_item_set_from_file(ki_path);
    REQUIRE(disk_gd.ok());
    REQUIRE(disk_ki.ok());
    CHECK(disk_gd.value() == initial_gd);
    CHECK(disk_ki.value() == initial_ki);
    CHECK(!std::filesystem::exists(forever_path));
}

TEST_CASE("Non-debug Option, KeyItem, and F2 persist cleanly without polluting original .sav files") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() /
                           "smashset_forever_normal_save_test");
    const auto save_dir = tmp.path / "Save";
    const auto gd_path = save_dir / "GameData.sav";
    const auto ki_path = save_dir / "KeyItemSet.sav";
    const auto forever_path = save_dir / "forever.dat";

    smashset::KeyItemSet owned = smashset::default_key_item_set();
    owned.owned_counts[2] = 2;

    smashset::Engine eng;
    eng.init_synthetic(make_min_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x12345678U,
                       smashset::Localization{},
                       owned,
                       tmp.path);
    (void)eng.take_audio_commands();
    advance_idle(eng, 12);

    // F2 writes forever.dat only (neither .sav exists yet).
    tap_key(eng, smashset::dik::kF2);
    CHECK(std::filesystem::exists(forever_path));
    CHECK(!std::filesystem::exists(gd_path));
    CHECK(!std::filesystem::exists(ki_path));
    const auto cfg_loaded = smashset::load_forever_config_from_file(forever_path);
    REQUIRE(cfg_loaded.ok());
    CHECK(cfg_loaded.value().language == smashset::Language::Japanese);

    // Option toggle + ESC writes exact 13-byte GameData.sav.
    tap_key(eng, smashset::dik::kDown);
    tap_key(eng, smashset::dik::kDown);
    tap_key(eng, smashset::dik::kDown);
    tap_key(eng, smashset::dik::kReturn);  // Option
    tap_key(eng, smashset::dik::kReturn);  // Toggle sight A -> B
    tap_key(eng, smashset::dik::kEscape);  // Save & return to Title
    REQUIRE(std::filesystem::exists(gd_path));
    CHECK(std::filesystem::file_size(gd_path) == smashset::kGameDataByteSize);
    const auto gd_loaded = smashset::load_game_data_from_file(gd_path);
    REQUIRE(gd_loaded.ok());
    CHECK(gd_loaded.value().is_sight_type_b());

    // KeyItem slot 4 assignment + ESC writes exact 169-byte KeyItemSet.sav.
    advance_idle(eng, 12);
    tap_key(eng, smashset::dik::kReturn);  // PlayModeSelect
    advance_idle(eng, 12);
    tap_key(eng, smashset::dik::kUp);      // 5 EXIT
    tap_key(eng, smashset::dik::kUp);      // 4 KEY-ITEM
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::KeyItem);
    CHECK(eng.key_item_cursor() == 2U);
    tap_key(eng, smashset::dik::k4);       // Assign item 2 -> slot 3 ('4')
    tap_key(eng, smashset::dik::kEscape);  // Save & return to PlayModeSelect
    REQUIRE(std::filesystem::exists(ki_path));
    CHECK(std::filesystem::file_size(ki_path) == smashset::kKeyItemSetByteSize);
    const auto ki_loaded = smashset::load_key_item_set_from_file(ki_path);
    REQUIRE(ki_loaded.ok());
    CHECK(ki_loaded.value().equipped_slots[3] == 2);
}
