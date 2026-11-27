#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <system_error>
#include <vector>

#include "core/audio_events.hpp"
#include "core/bmp_loader.hpp"
#include "core/engine.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "test_harness.hpp"

namespace {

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

[[nodiscard]] smashset::BmpImage make_font_sheet(std::int32_t gw,
                                                 std::int32_t gh,
                                                 smashset::Color32 fg) {
    return make_solid_bmp(gw * 8, gh * 12, fg);
}

[[nodiscard]] smashset::MenuAssets make_menu_assets() {
    smashset::MenuAssets assets;
    assets.title_logo = make_solid_bmp(200, 60, smashset::Color32{220, 240, 255, 255});
    assets.window_bg = make_solid_bmp(64, 16, smashset::Color32{0, 166, 219, 255});
    assets.window_h = make_solid_bmp(64, 6, smashset::Color32{254, 254, 254, 255});
    assets.window_v = make_solid_bmp(6, 64, smashset::Color32{254, 254, 254, 255});
    assets.win_corner = make_solid_bmp(12, 12, smashset::Color32{254, 254, 254, 255});
    assets.bg_default = make_solid_bmp(16, 16, smashset::Color32{16, 24, 48, 255});
    assets.menu_fonts[0].load(make_font_sheet(24, 24, smashset::Color32{80, 160, 255, 255}));
    assets.menu_fonts[1].load(make_font_sheet(24, 24, smashset::Color32{255, 60, 60, 255}));
    assets.mini_font.load(make_font_sheet(8, 9, smashset::Color32{255, 255, 255, 255}));
    return assets;
}

void advance(smashset::Engine& eng,
             const smashset::InputState& in,
             int count,
             std::vector<smashset::AudioCommand>* audio = nullptr) {
    for (int i = 0; i < count; ++i) {
        eng.tick(in);
        if (audio != nullptr) {
            auto cmds = eng.take_audio_commands();
            audio->insert(audio->end(), cmds.begin(), cmds.end());
        } else {
            (void)eng.take_audio_commands();
        }
    }
}

void tap(smashset::Engine& eng,
         std::uint8_t dik_code,
         std::vector<smashset::AudioCommand>* audio = nullptr) {
    smashset::InputState down;
    down.keys[dik_code] = true;
    advance(eng, down, 1, audio);
    smashset::InputState up;
    advance(eng, up, 1, audio);
}

[[nodiscard]] bool has_audio(const std::vector<smashset::AudioCommand>& cmds,
                             const smashset::AudioCommand& expected) {
    return std::find(cmds.begin(), cmds.end(), expected) != cmds.end();
}

}  // namespace

TEST_CASE("KeyConfScene enforces release debounce, forbidden/duplicate rules, AGAIN, ESC, and 6-byte save") {
    const std::filesystem::path tmp_dir =
        std::filesystem::temp_directory_path() / "smashset_keyconf_scene_test";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);

    smashset::KeyConfig initial = smashset::default_key_config();
    initial.p1.left = 0xAAU;
    initial.p1.action[2] = 0xBBU;
    initial.p2.right = 0xCCU;
    initial.p2.action[3] = 0xDDU;

    smashset::Engine eng;
    eng.init_synthetic(make_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       initial,
                       0x12345678U,
                       smashset::Localization{},
                       smashset::default_key_item_set(),
                       tmp_dir);
    (void)eng.take_audio_commands();

    smashset::InputState idle;
    advance(eng, idle, 10);

    // Navigate Title -> KEY CONF (index 2).
    tap(eng, smashset::dik::kDown);
    tap(eng, smashset::dik::kDown);
    CHECK(eng.current_cursor() == 2U);

    std::vector<smashset::AudioCommand> audio;
    tap(eng, smashset::dik::kReturn, &audio);
    CHECK(eng.current_scene() == smashset::SceneId::KeyConf);
    CHECK(eng.last_action() == smashset::MenuAction::OpenKeyConf);
    CHECK(eng.key_conf_step() == 0U);
    CHECK(has_audio(audio, smashset::AudioCommand::play_music(smashset::MusicTrack::Select, true)));

    // Masked key CapsLock is ignored silently.
    audio.clear();
    advance(eng, idle, 1);
    tap(eng, smashset::dik::kCapital, &audio);
    CHECK(eng.key_conf_step() == 0U);
    CHECK(!has_audio(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Baw)));

    // Forbidden keys (F1, 1, 8, Return, NumpadEnter) buzz with Baw and do not advance.
    for (std::uint8_t bad : {smashset::dik::kF1,
                             smashset::dik::k1,
                             smashset::dik::k8,
                             smashset::dik::kReturn,
                             smashset::dik::kNumpadEnter}) {
        audio.clear();
        tap(eng, bad, &audio);
        CHECK(eng.key_conf_step() == 0U);
        CHECK(has_audio(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Baw)));
    }

    // Holding a valid key across multiple frames only captures ONCE (release debounce!).
    smashset::InputState hold_q;
    hold_q.keys[smashset::dik::kQ] = true;
    audio.clear();
    advance(eng, hold_q, 5, &audio);
    CHECK(eng.key_conf_step() == 1U);
    advance(eng, idle, 1);

    // Pressing duplicate Q buzzes Baw and rejects.
    audio.clear();
    tap(eng, smashset::dik::kQ, &audio);
    CHECK(eng.key_conf_step() == 1U);
    CHECK(has_audio(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Baw)));

    // Capture remaining 5 distinct keys -> step == 6 opens menu (OK / AGAIN / EXIT).
    for (std::uint8_t k : {smashset::dik::kW,
                           smashset::dik::kE,
                           smashset::dik::kR,
                           smashset::dik::kT,
                           smashset::dik::kY}) {
        tap(eng, k);
    }
    CHECK(eng.key_conf_step() == 6U);
    advance(eng, idle, 10);
    CHECK(eng.is_menu_open());
    eng.render();

    // Selecting AGAIN (index 1) resets step back to 0 without saving.
    tap(eng, smashset::dik::kDown);
    CHECK(eng.current_cursor() == 1U);
    tap(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::KeyConf);
    CHECK(eng.key_conf_step() == 0U);
    CHECK(!std::filesystem::exists(tmp_dir / "Save" / "KeyConf.sav"));

    // Bind new 6 keys (U, I, O, J, K, L) and confirm OK (index 0).
    advance(eng, idle, 1);
    for (std::uint8_t k : {smashset::dik::kU,
                           smashset::dik::kI,
                           smashset::dik::kO,
                           smashset::dik::kJ,
                           smashset::dik::kK,
                           smashset::dik::kL}) {
        tap(eng, k);
    }
    REQUIRE(eng.key_conf_step() == 6U);
    advance(eng, idle, 10);
    tap(eng, smashset::dik::kReturn);  // Index 0: OK

    CHECK(eng.current_scene() == smashset::SceneId::Title);
    CHECK(eng.key_config().p1.up == smashset::dik::kU);
    CHECK(eng.key_config().p1.down == smashset::dik::kI);
    CHECK(eng.key_config().p1.action[0] == smashset::dik::kO);
    CHECK(eng.key_config().p2.up == smashset::dik::kJ);
    CHECK(eng.key_config().p2.down == smashset::dik::kK);
    CHECK(eng.key_config().p2.action[0] == smashset::dik::kL);

    // Unbound bytes (Left/Right & Action 1..3) MUST remain untouched.
    CHECK(eng.key_config().p1.left == 0xAAU);
    CHECK(eng.key_config().p1.action[2] == 0xBBU);
    CHECK(eng.key_config().p2.right == 0xCCU);
    CHECK(eng.key_config().p2.action[3] == 0xDDU);

    // Saved file exists cleanly as exact 16 bytes.
    const std::filesystem::path sav_path = tmp_dir / "Save" / "KeyConf.sav";
    REQUIRE(std::filesystem::exists(sav_path));
    CHECK(std::filesystem::file_size(sav_path) == smashset::kKeyConfigByteSize);
    const auto reloaded = smashset::load_key_config_from_file(sav_path);
    REQUIRE(reloaded.ok());
    CHECK(reloaded.value() == eng.key_config());

    // ESC during capture returns to Title with Cat2 without changing KeyConfig (use newly bound kI).
    advance(eng, idle, 10);
    tap(eng, smashset::dik::kI);
    tap(eng, smashset::dik::kI);
    tap(eng, smashset::dik::kReturn);  // KeyConf
    CHECK(eng.current_scene() == smashset::SceneId::KeyConf);
    advance(eng, idle, 1);
    tap(eng, smashset::dik::kA);
    CHECK(eng.key_conf_step() == 1U);
    audio.clear();
    tap(eng, smashset::dik::kEscape, &audio);
    CHECK(eng.current_scene() == smashset::SceneId::Title);
    CHECK(has_audio(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat2)));
    CHECK(eng.key_config().p1.up == smashset::dik::kU);

    // In Debug Mode, OK updates in memory but never touches disk Save/KeyConf.sav.
    eng.enable_debug_mode(false);
    advance(eng, idle, 10);
    tap(eng, smashset::dik::kI);
    tap(eng, smashset::dik::kI);
    tap(eng, smashset::dik::kReturn);
    advance(eng, idle, 1);
    for (std::uint8_t k : {smashset::dik::kZ,
                           smashset::dik::kX,
                           smashset::dik::kC,
                           smashset::dik::kV,
                           smashset::dik::kB,
                           smashset::dik::kN}) {
        tap(eng, k);
    }
    advance(eng, idle, 10);
    tap(eng, smashset::dik::kReturn);  // OK in debug mode
    CHECK(eng.key_config().p1.up == smashset::dik::kZ);
    const auto disk_after_debug = smashset::load_key_config_from_file(sav_path);
    REQUIRE(disk_after_debug.ok());
    CHECK(disk_after_debug.value().p1.up == smashset::dik::kU);

    std::filesystem::remove_all(tmp_dir, ec);
}
