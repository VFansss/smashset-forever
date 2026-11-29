#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "core/audio_events.hpp"
#include "core/bitmap_font.hpp"
#include "core/bmp_loader.hpp"
#include "core/engine.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_item_set.hpp"
#include "core/ranking.hpp"
#include "core/text_renderer.hpp"
#include "test_harness.hpp"
#include "translations/localization.hpp"
#include "translations/original_text_map.hpp"
#include "translations/text_keys.hpp"

namespace {

[[nodiscard]] smashset::BmpImage make_solid_bmp(std::int32_t w,
                                                std::int32_t h,
                                                smashset::Color32 color) {
    smashset::BmpImage img;
    img.width = w;
    img.height = h;
    img.bpp = 8;
    img.palette.resize(256, color);
    img.indices.assign(static_cast<std::size_t>(w * h), 1U);
    img.pixels.assign(static_cast<std::size_t>(w * h), color);
    return img;
}

[[nodiscard]] smashset::BmpImage make_checker_tile(std::int32_t w, std::int32_t h) {
    smashset::BmpImage img;
    img.width = w;
    img.height = h;
    img.bpp = 8;
    img.palette.resize(256, smashset::Color32{12, 24, 48, 255});
    img.pixels.resize(static_cast<std::size_t>(w * h));
    for (std::int32_t y = 0; y < h; ++y) {
        for (std::int32_t x = 0; x < w; ++x) {
            const bool stripe = ((x + y) % 4) == 0;
            img.pixels[static_cast<std::size_t>(y * w + x)] =
                stripe ? smashset::Color32{32, 64, 128, 255} : smashset::Color32{12, 24, 48, 255};
        }
    }
    return img;
}

[[nodiscard]] smashset::BmpImage make_menu_font_sheet(std::int32_t gw,
                                                      std::int32_t gh,
                                                      smashset::Color32 fg_color) {
    smashset::BmpImage img;
    img.width = gw * 8;
    img.height = gh * 12;
    img.bpp = 4;
    img.palette.resize(16, smashset::Color32{0, 0, 0, 255});
    img.pixels.assign(static_cast<std::size_t>(img.width * img.height),
                      smashset::Color32{0, 0, 0, 255});

    // Stamp an interior rectangle into every printable glyph (0x21..0x7F) so rendered text produces
    // verifiable non-black pixels with distinct font colors.
    for (std::uint32_t ch = 0x21U; ch < 0x80U; ++ch) {
        const auto idx = static_cast<std::int32_t>(ch - 0x20U);
        const std::int32_t ox = (idx % 8) * gw;
        const std::int32_t oy = (idx / 8) * gh;
        for (std::int32_t py = 2; py < gh - 2; ++py) {
            for (std::int32_t px = 2; px < gw - 2; ++px) {
                img.pixels[static_cast<std::size_t>((oy + py) * img.width + (ox + px))] = fg_color;
            }
        }
    }
    return img;
}

[[nodiscard]] smashset::MenuAssets make_synthetic_menu_assets() {
    smashset::MenuAssets assets;
    assets.title_logo = make_solid_bmp(400, 80, smashset::Color32{220, 240, 255, 255});
    assets.panel1 = make_solid_bmp(472, 170, smashset::Color32{20, 20, 40, 255});
    assets.panel2 = make_solid_bmp(304, 140, smashset::Color32{30, 30, 60, 255});
    assets.panel3 = make_solid_bmp(472, 170, smashset::Color32{15, 25, 35, 255});
    assets.window_bg = make_solid_bmp(640, 32, smashset::Color32{0, 166, 219, 255});
    assets.window_h = make_solid_bmp(640, 6, smashset::Color32{254, 254, 254, 255});
    assets.window_v = make_solid_bmp(6, 480, smashset::Color32{254, 254, 254, 255});
    assets.win_corner = make_solid_bmp(12, 12, smashset::Color32{254, 254, 254, 255});
    assets.bg_default = make_checker_tile(16, 16);
    assets.bg_tiles[2] = make_checker_tile(16, 16);

    assets.menu_fonts[0].load(make_menu_font_sheet(24, 24, smashset::Color32{40, 120, 255, 255}));
    assets.menu_fonts[1].load(make_menu_font_sheet(24, 24, smashset::Color32{255, 60, 60, 255}));
    assets.menu_fonts[2].load(make_menu_font_sheet(24, 24, smashset::Color32{255, 220, 40, 255}));
    assets.menu_fonts[3].load(make_menu_font_sheet(24, 24, smashset::Color32{180, 180, 180, 255}));
    assets.mini_font.load(make_menu_font_sheet(8, 9, smashset::Color32{255, 255, 255, 255}));

    assets.floor_default = make_solid_bmp(36, 48, smashset::Color32{86, 86, 100, 255});
    assets.floor_normal00 = make_solid_bmp(36, 48, smashset::Color32{0, 0, 0, 255});
    assets.floor_keyitem_tile = make_solid_bmp(36, 48, smashset::Color32{17, 204, 17, 255});
    assets.key_item_null_slot = make_solid_bmp(36, 36, smashset::Color32{80, 80, 80, 255});
    assets.key_item_cursor = make_solid_bmp(18, 18, smashset::Color32{255, 255, 40, 255});
    for (std::size_t i = 0; i < smashset::kKeyItemCount; ++i) {
        assets.key_item_icons[i] =
            make_solid_bmp(36, 36, smashset::Color32{80, 200, static_cast<std::uint8_t>(60 + i * 5), 255});
        assets.key_item_equipped_icons[i] =
            make_solid_bmp(36, 36, smashset::Color32{40, 90, static_cast<std::uint8_t>(40 + i * 3), 255});
    }
    return assets;
}

void advance_ticks(smashset::Engine& engine,
                   const smashset::InputState& input,
                   int count,
                   std::vector<smashset::AudioCommand>* collected_audio = nullptr) {
    for (int i = 0; i < count; ++i) {
        engine.tick(input);
        if (collected_audio != nullptr) {
            auto cmds = engine.take_audio_commands();
            collected_audio->insert(collected_audio->end(), cmds.begin(), cmds.end());
        } else {
            (void)engine.take_audio_commands();
        }
    }
}

void tap_key(smashset::Engine& engine,
             std::uint8_t dik_code,
             std::vector<smashset::AudioCommand>* collected_audio = nullptr) {
    smashset::InputState down;
    down.keys[dik_code] = true;
    advance_ticks(engine, down, 1, collected_audio);

    smashset::InputState up;
    advance_ticks(engine, up, 1, collected_audio);
}

[[nodiscard]] bool has_audio_cmd(const std::vector<smashset::AudioCommand>& cmds,
                                 const smashset::AudioCommand& expected) {
    return std::find(cmds.begin(), cmds.end(), expected) != cmds.end();
}

}  // namespace

TEST_CASE("Menu boot emits Title MIDI loop, opens frame over 10 ticks, and scrolls BG deterministically") {
    smashset::Engine eng1;
    smashset::Engine eng2;
    eng1.init_synthetic(make_synthetic_menu_assets(),
                        smashset::default_game_data(),
                        smashset::default_ranking_data(),
                        smashset::default_key_config(),
                        0x12345678U);
    eng2.init_synthetic(make_synthetic_menu_assets(),
                        smashset::default_game_data(),
                        smashset::default_ranking_data(),
                        smashset::default_key_config(),
                        0x12345678U);

    CHECK(eng1.assets_loaded());
    CHECK(eng1.current_scene() == smashset::SceneId::Title);
    CHECK(!eng1.is_menu_open());

    const auto boot_audio = eng1.take_audio_commands();
    REQUIRE(boot_audio.size() == 1U);
    CHECK(boot_audio[0] == smashset::AudioCommand::play_music(smashset::MusicTrack::Title, true));
    (void)eng2.take_audio_commands();

    eng1.render();
    eng2.render();
    const std::uint64_t hash0 = eng1.framebuffer().fnv1a_hash();
    CHECK(hash0 == eng2.framebuffer().fnv1a_hash());

    // During ticks 1..9 window is morphing: input is ignored and background scrolls cleanly.
    smashset::InputState down_press;
    down_press.keys[smashset::dik::kDown] = true;
    advance_ticks(eng1, down_press, 9);
    advance_ticks(eng2, down_press, 9);
    CHECK(!eng1.is_menu_open());
    CHECK(eng1.current_cursor() == 0U);
    CHECK(eng1.bg_scroller().pos_x() != 0.0);
    CHECK(eng1.bg_scroller().pos_y() != 0.0);

    eng1.render();
    eng2.render();
    const std::uint64_t hash9 = eng1.framebuffer().fnv1a_hash();
    CHECK(hash9 != hash0);
    CHECK(hash9 == eng2.framebuffer().fnv1a_hash());

    // Tick 10 completes window morph; menu items render on frame 10.
    smashset::InputState idle;
    advance_ticks(eng1, idle, 1);
    advance_ticks(eng2, idle, 1);
    CHECK(eng1.is_menu_open());

    eng1.render();
    eng2.render();
    const std::uint64_t hash10 = eng1.framebuffer().fnv1a_hash();
    CHECK(hash10 != hash9);
    CHECK(hash10 == eng2.framebuffer().fnv1a_hash());
}

TEST_CASE("Engine respects bgm_enabled=false and simple display mode flags") {
    smashset::GameData gd = smashset::default_game_data();
    gd.bgm_enabled = false;
    gd.display_flags = 2;

    smashset::Engine eng;
    eng.init_synthetic(make_synthetic_menu_assets(), gd);

    const auto boot_audio = eng.take_audio_commands();
    CHECK(boot_audio.empty());

    smashset::InputState idle;
    advance_ticks(eng, idle, 12);
    eng.render();

    // Simple mode suppresses tiled BG & panels: top-left corners remain black, Title logo suppressed.
    CHECK((eng.framebuffer().get_pixel(0, 0) == smashset::Color32{0, 0, 0, 255}));
    CHECK((eng.framebuffer().get_pixel(600, 10) == smashset::Color32{0, 0, 0, 255}));
}

TEST_CASE("Menu navigation wraps around, supports key repeat timing, and emits Select SFX") {
    smashset::Engine eng;
    eng.init_synthetic(make_synthetic_menu_assets());
    (void)eng.take_audio_commands();

    smashset::InputState idle;
    advance_ticks(eng, idle, 10);
    CHECK(eng.is_menu_open());

    // Down 5 times wraps 0 -> 1 -> 2 -> 3 -> 4 -> 0, each emitting SfxId::Select.
    std::vector<smashset::AudioCommand> audio;
    for (std::size_t expected : {1U, 2U, 3U, 4U, 0U}) {
        audio.clear();
        tap_key(eng, smashset::dik::kDown, &audio);
        CHECK(eng.current_cursor() == expected);
        CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Select)));
    }

    // Up from 0 wraps cleanly to 4 ("EXIT").
    audio.clear();
    tap_key(eng, smashset::dik::kUp, &audio);
    CHECK(eng.current_cursor() == 4U);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Select)));

    // Reset cursor to 0 and verify key repeat (> 18 held frames).
    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.current_cursor() == 0U);

    smashset::InputState hold_down;
    hold_down.keys[smashset::dik::kDown] = true;
    advance_ticks(eng, hold_down, 20);
    CHECK(eng.current_cursor() == 1U);
    advance_ticks(eng, hold_down, 1);
    CHECK(eng.current_cursor() == 2U);
}

TEST_CASE("PLAY enters PlayModeSelect inner menu, switches MIDI, and ESC or EXIT returns cleanly") {
    smashset::Engine eng;
    eng.init_synthetic(make_synthetic_menu_assets());
    (void)eng.take_audio_commands();

    smashset::InputState idle;
    advance_ticks(eng, idle, 10);

    // Confirm PLAY (cursor 0) with Enter -> PlayModeSelect.
    std::vector<smashset::AudioCommand> audio;
    tap_key(eng, smashset::dik::kReturn, &audio);
    CHECK(eng.current_scene() == smashset::SceneId::PlayModeSelect);
    CHECK(eng.last_action() == smashset::MenuAction::OpenPlayModeSelect);
    CHECK(!eng.is_menu_open());
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::stop_music()));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_music(smashset::MusicTrack::Select, true)));

    advance_ticks(eng, idle, 10);
    CHECK(eng.is_menu_open());
    CHECK(eng.current_cursor() == 0U);

    // ESC emits Cat2 SFX and returns to TitleScene with Title MIDI.
    audio.clear();
    tap_key(eng, smashset::dik::kEscape, &audio);
    CHECK(eng.current_scene() == smashset::SceneId::Title);
    CHECK(eng.last_action() == smashset::MenuAction::ReturnToTitle);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat2)));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_music(smashset::MusicTrack::Title, true)));

    // Re-enter PlayModeSelect via Space and leave via EXIT item (index 5).
    advance_ticks(eng, idle, 10);
    tap_key(eng, smashset::dik::kSpace);
    CHECK(eng.current_scene() == smashset::SceneId::PlayModeSelect);
    advance_ticks(eng, idle, 10);

    tap_key(eng, smashset::dik::kUp);
    CHECK(eng.current_cursor() == 5U);
    audio.clear();
    tap_key(eng, smashset::dik::kReturn, &audio);
    CHECK(eng.current_scene() == smashset::SceneId::Title);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
    CHECK(!eng.quit_requested());
}

TEST_CASE("PlayModeSelect enforces Ranking unlock gating with Baw SFX for locked modes") {
    smashset::RankingData ranking = smashset::default_ranking_data();
    smashset::Engine locked_eng;
    locked_eng.init_synthetic(
        make_synthetic_menu_assets(), smashset::default_game_data(), ranking);
    (void)locked_eng.take_audio_commands();

    smashset::InputState idle;
    advance_ticks(locked_eng, idle, 10);
    tap_key(locked_eng, smashset::dik::kReturn);
    advance_ticks(locked_eng, idle, 10);

    std::vector<smashset::AudioCommand> audio;
    tap_key(locked_eng, smashset::dik::kDown);
    CHECK(locked_eng.current_cursor() == 1U);
    tap_key(locked_eng, smashset::dik::kReturn, &audio);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Baw)));
    CHECK(!has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
    CHECK(locked_eng.current_scene() == smashset::SceneId::PlayModeSelect);

    tap_key(locked_eng, smashset::dik::kUp);
    CHECK(locked_eng.current_cursor() == 0U);
    audio.clear();
    tap_key(locked_eng, smashset::dik::kReturn, &audio);
    CHECK(locked_eng.last_action() == smashset::MenuAction::StartTrial);
    CHECK(locked_eng.current_scene() == smashset::SceneId::Trial);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));

    // Pause TRIAL via ESC, wait for pause menu, verify CONTINUE and ESC resume, then EXIT.
    tap_key(locked_eng, smashset::dik::kEscape);
    advance_ticks(locked_eng, idle, 10);
    tap_key(locked_eng, smashset::dik::kReturn);  // Index 0: CONTINUE
    CHECK(locked_eng.current_scene() == smashset::SceneId::Trial);
    CHECK(locked_eng.trial_session().phase() == smashset::TrialPhase::Playing);

    tap_key(locked_eng, smashset::dik::kEscape);
    advance_ticks(locked_eng, idle, 10);
    tap_key(locked_eng, smashset::dik::kEscape);  // ESC inside pause menu also resumes
    CHECK(locked_eng.current_scene() == smashset::SceneId::Trial);
    CHECK(locked_eng.trial_session().phase() == smashset::TrialPhase::Playing);

    tap_key(locked_eng, smashset::dik::kEscape);
    advance_ticks(locked_eng, idle, 10);
    tap_key(locked_eng, smashset::dik::kDown);    // Index 1: RESTART
    tap_key(locked_eng, smashset::dik::kDown);    // Index 2: EXIT
    audio.clear();
    tap_key(locked_eng, smashset::dik::kReturn, &audio);
    CHECK(locked_eng.current_scene() == smashset::SceneId::PlayModeSelect);
    CHECK(locked_eng.last_action() == smashset::MenuAction::ReturnToPlayModeSelect);

    ranking.trial.cleared = true;
    smashset::Engine unlocked_eng;
    unlocked_eng.init_synthetic(
        make_synthetic_menu_assets(), smashset::default_game_data(), ranking);
    (void)unlocked_eng.take_audio_commands();
    advance_ticks(unlocked_eng, idle, 10);
    tap_key(unlocked_eng, smashset::dik::kReturn);
    advance_ticks(unlocked_eng, idle, 10);

    tap_key(unlocked_eng, smashset::dik::kDown);
    audio.clear();
    tap_key(unlocked_eng, smashset::dik::kReturn, &audio);
    CHECK(unlocked_eng.last_action() == smashset::MenuAction::StartSpeed);
    CHECK(unlocked_eng.current_scene() == smashset::SceneId::Trial);
    CHECK(unlocked_eng.trial_session().mode() == smashset::SinglePlayMode::Speed);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
}

TEST_CASE("OptionScene toggles Sight, BGM live, and Draw Type cleanly, and ESC returns to Title") {
    smashset::Engine eng;
    eng.init_synthetic(make_synthetic_menu_assets());
    (void)eng.take_audio_commands();

    smashset::InputState idle;
    advance_ticks(eng, idle, 10);

    // Move to OPTION (3) and confirm.
    tap_key(eng, smashset::dik::kUp);  // 4 EXIT
    tap_key(eng, smashset::dik::kUp);  // 3 OPTION
    CHECK(eng.current_cursor() == 3U);

    std::vector<smashset::AudioCommand> audio;
    tap_key(eng, smashset::dik::kReturn, &audio);
    CHECK(eng.current_scene() == smashset::SceneId::Option);
    CHECK(eng.last_action() == smashset::MenuAction::OpenOption);
    CHECK(eng.option_cursor() == 0U);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_music(smashset::MusicTrack::Select, true)));

    // Toggle Sight Type (0) via Return.
    CHECK(!eng.game_data().is_sight_type_b());
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.game_data().is_sight_type_b());

    // Down to Music (1), toggle OFF stops music immediately, toggle ON restarts Select MIDI.
    audio.clear();
    tap_key(eng, smashset::dik::kDown, &audio);
    CHECK(eng.option_cursor() == 1U);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Select)));

    audio.clear();
    tap_key(eng, smashset::dik::kReturn, &audio);
    CHECK(!eng.game_data().bgm_enabled);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::stop_music()));

    audio.clear();
    tap_key(eng, smashset::dik::kReturn, &audio);
    CHECK(eng.game_data().bgm_enabled);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_music(smashset::MusicTrack::Select, true)));

    // Down to Draw Type (2), toggle Simple mode ON, Down to Full Screen (3), toggle ON, wrap cleanly.
    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.option_cursor() == 2U);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.game_data().is_simple_mode());

    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.option_cursor() == 3U);
    CHECK(!eng.fullscreen_enabled());
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.fullscreen_enabled());
    eng.render();

    // Host-owned fullscreen (Web/Android): the option is locked, Enter does not toggle it, and the engine
    // never asks the platform for fullscreen even if the saved preference is ON.
    eng.set_fullscreen_option_available(false);
    CHECK(!eng.fullscreen_enabled());
    CHECK(eng.forever_config().fullscreen);
    audio.clear();
    tap_key(eng, smashset::dik::kReturn, &audio);
    CHECK(eng.forever_config().fullscreen);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat2)));
    eng.render();
    eng.set_fullscreen_option_available(true);
    CHECK(eng.fullscreen_enabled());

    // Down moves to Language (4), cycles EN -> JA -> IT -> EN, and Left steps backwards.
    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.option_cursor() == 4U);
    CHECK(eng.language() == smashset::Language::English);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.language() == smashset::Language::Japanese);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.language() == smashset::Language::Italian);
    tap_key(eng, smashset::dik::kLeft);
    CHECK(eng.language() == smashset::Language::Japanese);
    tap_key(eng, smashset::dik::kLeft);
    CHECK(eng.language() == smashset::Language::English);

    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.option_cursor() == 0U);
    tap_key(eng, smashset::dik::kUp);
    CHECK(eng.option_cursor() == 4U);
    tap_key(eng, smashset::dik::kUp);
    CHECK(eng.option_cursor() == 3U);

    audio.clear();
    tap_key(eng, smashset::dik::kEscape, &audio);
    CHECK(eng.current_scene() == smashset::SceneId::Title);
    CHECK(eng.last_action() == smashset::MenuAction::ReturnToTitle);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat2)));
}

TEST_CASE("Web/Android BACKSPACE-back: OPTION Back row and BACKSPACE leave OPTION and KEY CONF") {
    smashset::Engine eng;
    eng.init_synthetic(make_synthetic_menu_assets());
    eng.set_backspace_back_enabled(true);
    (void)eng.take_audio_commands();
    smashset::InputState idle;
    advance_ticks(eng, idle, 10);

    // OPTION: wraps through the extra Back row (5); Enter on it returns to Title.
    tap_key(eng, smashset::dik::kUp);  // 4 EXIT
    tap_key(eng, smashset::dik::kUp);  // 3 OPTION
    tap_key(eng, smashset::dik::kReturn);
    REQUIRE(eng.current_scene() == smashset::SceneId::Option);
    tap_key(eng, smashset::dik::kUp);
    CHECK(eng.option_cursor() == 5U);
    eng.render();
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::Title);

    // OPTION again: BACKSPACE returns to Title.
    advance_ticks(eng, idle, 10);
    for (int i = 0; i < 5 && eng.current_cursor() != 3U; ++i) {
        tap_key(eng, smashset::dik::kUp);
    }
    tap_key(eng, smashset::dik::kReturn);
    REQUIRE(eng.current_scene() == smashset::SceneId::Option);
    tap_key(eng, smashset::dik::kBackspace);
    CHECK(eng.current_scene() == smashset::SceneId::Title);

    // KEY CONF (2): BACKSPACE during capture returns to Title instead of being bound.
    advance_ticks(eng, idle, 10);
    for (int i = 0; i < 5 && eng.current_cursor() != 2U; ++i) {
        tap_key(eng, smashset::dik::kUp);
    }
    tap_key(eng, smashset::dik::kReturn);
    REQUIRE(eng.current_scene() == smashset::SceneId::KeyConf);
    tap_key(eng, smashset::dik::kBackspace);
    CHECK(eng.current_scene() == smashset::SceneId::Title);
}

TEST_CASE("Android: VS hidden from the title menu, entries keep their actions") {
    smashset::Engine eng;
    eng.set_vs_mode_available(false);
    eng.init_synthetic(make_synthetic_menu_assets());
    (void)eng.take_audio_commands();
    smashset::InputState idle;
    advance_ticks(eng, idle, 10);

    // PLAY(0) KEY CONF(1) OPTION(2) EXIT(3): Up from PLAY wraps to EXIT, then OPTION.
    tap_key(eng, smashset::dik::kUp);
    CHECK(eng.current_cursor() == 3U);
    tap_key(eng, smashset::dik::kUp);
    CHECK(eng.current_cursor() == 2U);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::Option);
    CHECK(eng.last_action() == smashset::MenuAction::OpenOption);
    tap_key(eng, smashset::dik::kEscape);
    REQUIRE(eng.current_scene() == smashset::SceneId::Title);

    // The entry right below PLAY is KEY CONF, never VS.
    advance_ticks(eng, idle, 10);
    for (int i = 0; i < 4 && eng.current_cursor() != 1U; ++i) {
        tap_key(eng, smashset::dik::kDown);
    }
    REQUIRE(eng.current_cursor() == 1U);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::KeyConf);
    CHECK(eng.last_action() == smashset::MenuAction::OpenKeyConf);
    eng.render();
}

TEST_CASE("Android: VS and KEY CONF hidden, the title menu is PLAY, OPTION, EXIT") {
    smashset::Engine eng;
    eng.set_vs_mode_available(false);
    eng.set_key_conf_available(false);
    eng.init_synthetic(make_synthetic_menu_assets());
    (void)eng.take_audio_commands();
    smashset::InputState idle;
    advance_ticks(eng, idle, 10);

    // PLAY(0) OPTION(1) EXIT(2): Down from PLAY reaches OPTION, Up from PLAY wraps to EXIT.
    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.current_cursor() == 1U);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::Option);
    tap_key(eng, smashset::dik::kEscape);
    REQUIRE(eng.current_scene() == smashset::SceneId::Title);
    advance_ticks(eng, idle, 10);
    for (int i = 0; i < 3 && eng.current_cursor() != 0U; ++i) {
        tap_key(eng, smashset::dik::kUp);
    }
    REQUIRE(eng.current_cursor() == 0U);
    tap_key(eng, smashset::dik::kUp);
    CHECK(eng.current_cursor() == 2U);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.last_action() == smashset::MenuAction::ExitGame);
    eng.render();
}

TEST_CASE("Android: OPTION hides the Full Screen row and keeps the others in order") {
    smashset::Engine eng;
    eng.set_vs_mode_available(false);
    eng.set_fullscreen_option_hidden(true);
    eng.set_fullscreen_option_available(false);
    eng.init_synthetic(make_synthetic_menu_assets());
    eng.set_backspace_back_enabled(true);
    (void)eng.take_audio_commands();
    smashset::InputState idle;
    advance_ticks(eng, idle, 10);

    tap_key(eng, smashset::dik::kUp);  // EXIT
    tap_key(eng, smashset::dik::kUp);  // OPTION
    tap_key(eng, smashset::dik::kReturn);
    REQUIRE(eng.current_scene() == smashset::SceneId::Option);

    // Rows: Sight(0) BGM(1) Draw(2) Language(3) Back(4).
    tap_key(eng, smashset::dik::kDown);
    tap_key(eng, smashset::dik::kDown);
    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.option_cursor() == 3U);
    CHECK(eng.language() == smashset::Language::English);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.language() == smashset::Language::Japanese);
    CHECK(!eng.forever_config().fullscreen);
    tap_key(eng, smashset::dik::kLeft);
    CHECK(eng.language() == smashset::Language::English);
    eng.render();

    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.option_cursor() == 4U);
    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.option_cursor() == 0U);
    tap_key(eng, smashset::dik::kUp);
    CHECK(eng.option_cursor() == 4U);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::Title);
    CHECK(!eng.fullscreen_enabled());
}

TEST_CASE("Web/Android BACKSPACE-back: BACKSPACE saves and leaves KEY-ITEM") {
    smashset::KeyItemSet owned = smashset::default_key_item_set();
    owned.owned_counts[1] = 1;
    smashset::Engine eng;
    eng.init_synthetic(make_synthetic_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x12345678U,
                       smashset::Localization{},
                       owned);
    eng.set_backspace_back_enabled(true);
    (void)eng.take_audio_commands();
    smashset::InputState idle;
    advance_ticks(eng, idle, 10);
    tap_key(eng, smashset::dik::kReturn);  // -> PlayModeSelect
    advance_ticks(eng, idle, 10);
    tap_key(eng, smashset::dik::kUp);      // 5 EXIT
    tap_key(eng, smashset::dik::kUp);      // 4 KEY-ITEM
    tap_key(eng, smashset::dik::kReturn);
    REQUIRE(eng.current_scene() == smashset::SceneId::KeyItem);
    eng.render();
    tap_key(eng, smashset::dik::kBackspace);
    CHECK(eng.current_scene() == smashset::SceneId::PlayModeSelect);
}

TEST_CASE("Desktop default: BACKSPACE does not leave OPTION and there is no Back row") {
    smashset::Engine eng;
    eng.init_synthetic(make_synthetic_menu_assets());
    (void)eng.take_audio_commands();
    smashset::InputState idle;
    advance_ticks(eng, idle, 10);
    tap_key(eng, smashset::dik::kUp);
    tap_key(eng, smashset::dik::kUp);
    tap_key(eng, smashset::dik::kReturn);
    REQUIRE(eng.current_scene() == smashset::SceneId::Option);
    tap_key(eng, smashset::dik::kUp);
    CHECK(eng.option_cursor() == 4U);
    tap_key(eng, smashset::dik::kBackspace);
    CHECK(eng.current_scene() == smashset::SceneId::Option);
}

TEST_CASE("KeyItemScene renders green felt grid, skips unowned items, and assigns via 1-8 only") {
    smashset::KeyItemSet owned = smashset::default_key_item_set();
    owned.owned_counts[1] = 2;   // Recover1
    owned.owned_counts[15] = 4;  // StagePass (max!)

    smashset::Engine eng;
    eng.init_synthetic(make_synthetic_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x12345678U,
                       smashset::Localization{},
                       owned);
    (void)eng.take_audio_commands();

    smashset::InputState idle;
    advance_ticks(eng, idle, 10);
    tap_key(eng, smashset::dik::kReturn);  // -> PlayModeSelect
    advance_ticks(eng, idle, 10);
    tap_key(eng, smashset::dik::kUp);      // 5 EXIT
    tap_key(eng, smashset::dik::kUp);      // 4 KEY-ITEM
    CHECK(eng.current_cursor() == 4U);

    std::vector<smashset::AudioCommand> audio;
    tap_key(eng, smashset::dik::kReturn, &audio);
    CHECK(eng.current_scene() == smashset::SceneId::KeyItem);
    CHECK(eng.last_action() == smashset::MenuAction::OpenKeyItem);
    CHECK(eng.key_item_cursor() == 1U);  // First owned item.
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));

    // F1..F8 must NOT equip slots; F2 continues to toggle language cleanly.
    audio.clear();
    tap_key(eng, smashset::dik::kF1, &audio);
    CHECK(eng.key_item_set().equipped_slots[0] == -1);
    CHECK(!has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Poko)));

    audio.clear();
    tap_key(eng, smashset::dik::kF2, &audio);
    CHECK(eng.language() == smashset::Language::Japanese);
    CHECK(eng.key_item_set().equipped_slots[1] == -1);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Pi)));
    tap_key(eng, smashset::dik::kF2);  // Back to English

    // Pressing '1' equips Recover1 into slot 0 and emits SfxId::Poko.
    audio.clear();
    tap_key(eng, smashset::dik::k1, &audio);
    CHECK(eng.key_item_set().equipped_slots[0] == 1);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Poko)));

    // Pressing Down skips unowned 2..14 and lands on StagePass (15).
    audio.clear();
    tap_key(eng, smashset::dik::kDown, &audio);
    CHECK(eng.key_item_cursor() == 15U);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Select)));

    // Pressing '8' equips StagePass into slot 7.
    audio.clear();
    tap_key(eng, smashset::dik::k8, &audio);
    CHECK(eng.key_item_set().equipped_slots[7] == 15);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Poko)));

    // Rendering KeyItemScene produces deterministic non-black green felt pixels and zero crashes.
    advance_ticks(eng, idle, 12);
    eng.render();
    const std::uint64_t hash_a = eng.framebuffer().fnv1a_hash();
    advance_ticks(eng, idle, 6);
    eng.render();
    const std::uint64_t hash_b = eng.framebuffer().fnv1a_hash();
    CHECK(hash_a != hash_b);  // Cursor bob / BG scroll changes frame deterministically.

    // ESC returns to PlayModeSelect with Cat2 SFX.
    audio.clear();
    tap_key(eng, smashset::dik::kEscape, &audio);
    CHECK(eng.current_scene() == smashset::SceneId::PlayModeSelect);
    CHECK(eng.last_action() == smashset::MenuAction::ReturnToPlayModeSelect);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat2)));

    // When 0 items are owned, pressing 1-8 rejects with SfxId::Baw.
    smashset::Engine empty_eng;
    empty_eng.init_synthetic(make_synthetic_menu_assets());
    (void)empty_eng.take_audio_commands();
    advance_ticks(empty_eng, idle, 10);
    tap_key(empty_eng, smashset::dik::kReturn);
    advance_ticks(empty_eng, idle, 10);
    tap_key(empty_eng, smashset::dik::kUp);
    tap_key(empty_eng, smashset::dik::kUp);
    tap_key(empty_eng, smashset::dik::kReturn);
    CHECK(empty_eng.current_scene() == smashset::SceneId::KeyItem);
    audio.clear();
    tap_key(empty_eng, smashset::dik::k5, &audio);
    CHECK(empty_eng.key_item_set().equipped_slots[4] == -1);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Baw)));
}

TEST_CASE("Title EXIT item quits cleanly and ESC focuses EXIT without quitting") {
    smashset::Engine eng_exit;
    eng_exit.init_synthetic(make_synthetic_menu_assets());
    (void)eng_exit.take_audio_commands();

    smashset::InputState idle;
    advance_ticks(eng_exit, idle, 10);
    tap_key(eng_exit, smashset::dik::kUp);
    CHECK(eng_exit.current_cursor() == 4U);

    std::vector<smashset::AudioCommand> audio;
    tap_key(eng_exit, smashset::dik::kReturn, &audio);
    CHECK(eng_exit.quit_requested());
    CHECK(eng_exit.last_action() == smashset::MenuAction::ExitGame);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::stop_music()));

    smashset::Engine eng_esc;
    eng_esc.init_synthetic(make_synthetic_menu_assets());
    (void)eng_esc.take_audio_commands();
    advance_ticks(eng_esc, idle, 10);

    audio.clear();
    tap_key(eng_esc, smashset::dik::kEscape, &audio);
    CHECK(!eng_esc.quit_requested());
    CHECK(eng_esc.current_cursor() == 4U);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Select)));
    CHECK(!has_audio_cmd(audio, smashset::AudioCommand::stop_music()));

    // Pressing ESC while already on EXIT stays on EXIT without quitting or re-playing SFX.
    audio.clear();
    tap_key(eng_esc, smashset::dik::kEscape, &audio);
    CHECK(!eng_esc.quit_requested());
    CHECK(eng_esc.current_cursor() == 4U);
    CHECK(audio.empty());

    // Confirming EXIT afterwards cleanly quits and stops music.
    audio.clear();
    tap_key(eng_esc, smashset::dik::kReturn, &audio);
    CHECK(eng_esc.quit_requested());
    CHECK(eng_esc.last_action() == smashset::MenuAction::ExitGame);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::stop_music()));
}

TEST_CASE("SAVEDATA opens from the title without replacing the EXIT shortcut") {
    for (const bool desktop_entries : {true, false}) {
        smashset::Engine engine;
        engine.set_save_data_available(true);
        engine.set_vs_mode_available(desktop_entries);
        engine.set_key_conf_available(desktop_entries);
        engine.init_synthetic(make_synthetic_menu_assets());
        advance_ticks(engine, smashset::InputState{}, 10);

        tap_key(engine, smashset::dik::kEscape);
        const auto exit_row = desktop_entries ? 5U : 3U;
        CHECK(engine.current_cursor() == exit_row);
        CHECK(!engine.quit_requested());
        tap_key(engine, smashset::dik::kUp);
        CHECK(engine.current_cursor() == exit_row - 1);
        tap_key(engine, smashset::dik::kReturn);
        CHECK(engine.current_scene() == smashset::SceneId::Title);
        CHECK(engine.take_save_data_request());
        CHECK(!engine.take_save_data_request());
        CHECK(!engine.quit_requested());

        tap_key(engine, smashset::dik::kEscape);
        tap_key(engine, smashset::dik::kReturn);
        CHECK(engine.quit_requested());
    }
}

namespace {

class RecordingTextRenderer final : public smashset::ITextRenderer {
public:
    struct DrawCall {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::string text;
        smashset::Color32 color;
    };

    void draw_outlined_text(smashset::Framebuffer& fb,
                            std::int32_t x,
                            std::int32_t y,
                            std::string_view utf8_text,
                            smashset::Color32 color,
                            std::optional<smashset::Rect> clip_rect) override {
        (void)fb;
        (void)clip_rect;
        calls.push_back(DrawCall{x, y, std::string(utf8_text), color});
    }

    [[nodiscard]] std::string_view name() const noexcept override { return "RecordingTextRenderer"; }

    std::vector<DrawCall> calls;
};

}  // namespace

TEST_CASE("F2 toggles English and Japanese live, emits Pi SFX, and uses ITextRenderer") {
    smashset::Localization loc;
    std::vector<std::uint8_t> pe(0x200U + 0x1000U, 0U);
    pe[0] = 'M';
    pe[1] = 'Z';
    pe[0x3C] = 0x80U;
    pe[0x80] = 'P';
    pe[0x81] = 'E';
    pe[0x84] = 0x4CU;
    pe[0x85] = 0x01U;
    pe[0x86] = 1U;
    pe[0x94] = 224U;
    pe[0x98] = 0x0BU;
    pe[0x99] = 0x01U;
    pe[0xB4] = 0x00U;
    pe[0xB5] = 0x00U;
    pe[0xB6] = 0x40U;
    pe[0xB7] = 0x00U;
    const std::size_t sec = 0x98U + 224U;
    pe[sec + 8U] = 0x00U;
    pe[sec + 9U] = 0x10U;
    pe[sec + 12U] = 0x00U;
    pe[sec + 13U] = 0xF0U;
    pe[sec + 14U] = 0x08U;
    pe[sec + 16U] = 0x00U;
    pe[sec + 17U] = 0x10U;
    pe[sec + 21U] = 0x02U;
    const std::string_view ja_play = "JA_PLAY_DESC";
    const std::size_t off = 0x200U + (0x0048FD40U - 0x0048F000U);
    for (std::size_t i = 0; i < ja_play.size(); ++i) {
        pe[off + i] = static_cast<std::uint8_t>(ja_play[i]);
    }
    REQUIRE(loc.load_original_japanese_from_bytes(pe) == 1U);

    RecordingTextRenderer mock_renderer;
    smashset::Engine eng;
    eng.init_synthetic(make_synthetic_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x12345678U,
                       loc);
    eng.set_text_renderer(&mock_renderer);
    (void)eng.take_audio_commands();

    CHECK(eng.language() == smashset::Language::English);
    eng.render();
    const bool has_en_log = std::any_of(mock_renderer.calls.begin(),
                                        mock_renderer.calls.end(),
                                        [](const auto& c) {
                                            return c.text.find("[PLAY]") != std::string::npos;
                                        });
    CHECK(has_en_log);

    std::vector<smashset::AudioCommand> audio;
    tap_key(eng, smashset::dik::kF2, &audio);
    CHECK(eng.language() == smashset::Language::Japanese);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Pi)));

    mock_renderer.calls.clear();
    eng.render();
    const bool has_ja_log = std::any_of(mock_renderer.calls.begin(),
                                        mock_renderer.calls.end(),
                                        [&](const auto& c) { return c.text == ja_play; });
    CHECK(has_ja_log);

    audio.clear();
    tap_key(eng, smashset::dik::kF2, &audio);
    CHECK(eng.language() == smashset::Language::Italian);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Pi)));

    audio.clear();
    tap_key(eng, smashset::dik::kF2, &audio);
    CHECK(eng.language() == smashset::Language::English);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Pi)));
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("Integration check with _original_gamefiles resolves all audio, KeyItem sprites, and scenes") {
    const std::filesystem::path data_root =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles";
    if (!std::filesystem::exists(data_root / "Data" / "BMP")) {
        std::cout << "  [SKIP] _original_gamefiles/Data/BMP not present.\n";
        return;
    }

    smashset::Engine eng;
    eng.init(data_root, 0x12345678U);
    REQUIRE(eng.assets_loaded());

    // Every verified MIDI (6) and WAV (51) path must resolve on disk.
    for (std::size_t m = 0; m < smashset::kMusicTrackCount; ++m) {
        CHECK(eng.resolve_asset(smashset::music_track_relative_path(
                                    static_cast<smashset::MusicTrack>(m)))
                  .has_value());
    }
    for (std::size_t s = smashset::kSfxMinId; s <= smashset::kSfxMaxId; ++s) {
        CHECK(eng.resolve_asset(smashset::sfx_relative_path(static_cast<smashset::SfxId>(s)))
                  .has_value());
    }

    // All KeyItem scene BMPs and all 30 item sprites must resolve cleanly.
    CHECK(eng.resolve_asset("Data/BMP/Block/Floor_Normal00.bmp").has_value());
    CHECK(eng.resolve_asset("Data/BMP/Block/Floor_Normal04.bmp").has_value());
    CHECK(eng.resolve_asset("Data/BMP/Item/Null_Item.bmp").has_value());
    CHECK(eng.resolve_asset("Data/BMP/KeyItemCursor.bmp").has_value());
    for (const auto& meta : smashset::kKeyItemCatalog) {
        const std::string stem(meta.asset_stem);
        CHECK(eng.resolve_asset("Data/BMP/Item/KeyItem_" + stem + ".bmp").has_value());
        CHECK(eng.resolve_asset("Data/BMP/Item/NullItem_" + stem + ".bmp").has_value());
    }

    if (eng.resolve_asset("SmashSet.exe").has_value()) {
        CHECK(eng.localization().original_japanese_count() ==
              smashset::kOriginalJaStringRefs.size());
    }

    // Enable debug mode strictly in RAM (never saves to _original_gamefiles/Save) and step all 4 scenes.
    eng.enable_debug_mode(false);
    (void)eng.take_audio_commands();
    smashset::InputState idle;
    advance_ticks(eng, idle, 12);
    eng.render();
    const std::uint64_t title_hash_12 = eng.framebuffer().fnv1a_hash();

    advance_ticks(eng, idle, 4);
    eng.render();
    const std::uint64_t title_hash_16 = eng.framebuffer().fnv1a_hash();
    CHECK(title_hash_12 != title_hash_16);

    // Visit OptionScene and return to Title.
    tap_key(eng, smashset::dik::kUp);
    tap_key(eng, smashset::dik::kUp);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::Option);
    advance_ticks(eng, idle, 12);
    eng.render();
    tap_key(eng, smashset::dik::kEscape);
    CHECK(eng.current_scene() == smashset::SceneId::Title);

    // PLAY -> PlayModeSelect -> KeyItemScene -> PlayModeSelect -> Title -> EXIT.
    advance_ticks(eng, idle, 12);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::PlayModeSelect);
    advance_ticks(eng, idle, 12);
    eng.render();
    const std::uint64_t select_hash = eng.framebuffer().fnv1a_hash();
    CHECK(select_hash != title_hash_16);

    tap_key(eng, smashset::dik::kUp);
    tap_key(eng, smashset::dik::kUp);
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::KeyItem);
    advance_ticks(eng, idle, 12);
    eng.render();
    const std::uint64_t keyitem_hash = eng.framebuffer().fnv1a_hash();
    CHECK(keyitem_hash != select_hash);

    tap_key(eng, smashset::dik::kEscape);
    CHECK(eng.current_scene() == smashset::SceneId::PlayModeSelect);
    advance_ticks(eng, idle, 12);
    tap_key(eng, smashset::dik::kEscape);
    CHECK(eng.current_scene() == smashset::SceneId::Title);
    advance_ticks(eng, idle, 12);
    tap_key(eng, smashset::dik::kEscape);
    CHECK(eng.current_cursor() == 4U);
    CHECK(!eng.quit_requested());
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.quit_requested());
}
#endif
