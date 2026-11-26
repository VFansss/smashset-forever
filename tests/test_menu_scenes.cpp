#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>

#include "core/audio_events.hpp"
#include "core/bitmap_font.hpp"
#include "core/bmp_loader.hpp"
#include "core/engine.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/ranking.hpp"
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
    // Tick 1: JustPressed -> moves to 1. Ticks 2..20 (19 held frames): hold timer builds to 19.
    advance_ticks(eng, hold_down, 20);
    CHECK(eng.current_cursor() == 1U);
    // Tick 21: repeat fires -> cursor becomes 2!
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
    CHECK(!eng.is_menu_open());  // 10-frame morph back in progress.
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::stop_music()));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_music(smashset::MusicTrack::Select, true)));

    // Morph completes after 10 ticks.
    advance_ticks(eng, idle, 10);
    CHECK(eng.is_menu_open());
    CHECK(eng.current_cursor() == 0U);

    // Verify ESC on PlayModeSelect emits Cat2 SFX and returns to TitleScene with Title MIDI.
    audio.clear();
    tap_key(eng, smashset::dik::kEscape, &audio);
    CHECK(eng.current_scene() == smashset::SceneId::Title);
    CHECK(eng.last_action() == smashset::MenuAction::ReturnToTitle);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat2)));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_music(smashset::MusicTrack::Title, true)));

    // Re-enter PlayModeSelect via Space (P1 Action 0) and leave via EXIT item (index 5).
    advance_ticks(eng, idle, 10);
    tap_key(eng, smashset::dik::kSpace);
    CHECK(eng.current_scene() == smashset::SceneId::PlayModeSelect);
    advance_ticks(eng, idle, 10);

    tap_key(eng, smashset::dik::kUp);  // wraps from 0 to 5 ("EXIT").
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
    tap_key(locked_eng, smashset::dik::kReturn);  // -> PlayModeSelect
    advance_ticks(locked_eng, idle, 10);

    // TRIAL (0) is always unlocked.
    std::vector<smashset::AudioCommand> audio;
    tap_key(locked_eng, smashset::dik::kReturn, &audio);
    CHECK(locked_eng.last_action() == smashset::MenuAction::StartTrialStub);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));

    // SPEED (1) is locked when trial.cleared == false -> emits SfxId::Baw and stays idle.
    tap_key(locked_eng, smashset::dik::kDown);
    CHECK(locked_eng.current_cursor() == 1U);
    audio.clear();
    tap_key(locked_eng, smashset::dik::kReturn, &audio);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Baw)));
    CHECK(!has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
    CHECK(locked_eng.last_action() == smashset::MenuAction::StartTrialStub);

    // Unlock SPEED by clearing Trial.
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
    CHECK(unlocked_eng.last_action() == smashset::MenuAction::StartSpeedStub);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
}

TEST_CASE("Title EXIT item and ESC cleanly signal quit_requested and stop music") {
    smashset::Engine eng_exit;
    eng_exit.init_synthetic(make_synthetic_menu_assets());
    (void)eng_exit.take_audio_commands();

    smashset::InputState idle;
    advance_ticks(eng_exit, idle, 10);
    tap_key(eng_exit, smashset::dik::kUp);  // wraps 0 -> 4 ("EXIT")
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
    CHECK(eng_esc.quit_requested());
    CHECK(eng_esc.last_action() == smashset::MenuAction::ExitGame);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat2)));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::stop_music()));
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("Integration check with _original_gamefiles resolves all audio and steps full menu flow") {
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

    (void)eng.take_audio_commands();
    smashset::InputState idle;
    advance_ticks(eng, idle, 12);
    eng.render();
    const std::uint64_t title_hash_12 = eng.framebuffer().fnv1a_hash();

    advance_ticks(eng, idle, 4);
    eng.render();
    const std::uint64_t title_hash_16 = eng.framebuffer().fnv1a_hash();
    CHECK(title_hash_12 != title_hash_16);

    // PLAY -> PlayModeSelect -> render -> ESC -> Title -> EXIT.
    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::PlayModeSelect);
    advance_ticks(eng, idle, 12);
    eng.render();
    const std::uint64_t select_hash = eng.framebuffer().fnv1a_hash();
    CHECK(select_hash != title_hash_16);

    tap_key(eng, smashset::dik::kEscape);
    CHECK(eng.current_scene() == smashset::SceneId::Title);
    advance_ticks(eng, idle, 12);
    tap_key(eng, smashset::dik::kEscape);
    CHECK(eng.quit_requested());
}
#endif
