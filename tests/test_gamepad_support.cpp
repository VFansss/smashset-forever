#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <system_error>
#include <vector>

#include "core/audio_events.hpp"
#include "core/bmp_loader.hpp"
#include "core/engine.hpp"
#include "core/forever_config.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "core/key_item_set.hpp"
#include "core/ranking.hpp"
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

[[nodiscard]] smashset::BmpImage make_font_sheet(std::int32_t gw,
                                                 std::int32_t gh,
                                                 smashset::Color32 fg_color) {
    smashset::BmpImage img;
    img.width = gw * 8;
    img.height = gh * 12;
    img.bpp = 4;
    img.palette.resize(16, smashset::Color32{0, 0, 0, 255});
    img.pixels.assign(static_cast<std::size_t>(img.width * img.height),
                      smashset::Color32{0, 0, 0, 255});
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

[[nodiscard]] smashset::MenuAssets make_menu_assets() {
    smashset::MenuAssets assets;
    assets.title_logo = make_solid_bmp(400, 80, smashset::Color32{220, 240, 255, 255});
    assets.panel1 = make_solid_bmp(472, 170, smashset::Color32{20, 20, 40, 255});
    assets.panel2 = make_solid_bmp(304, 140, smashset::Color32{30, 30, 60, 255});
    assets.panel3 = make_solid_bmp(472, 170, smashset::Color32{15, 25, 35, 255});
    assets.window_bg = make_solid_bmp(640, 32, smashset::Color32{0, 166, 219, 255});
    assets.window_h = make_solid_bmp(640, 6, smashset::Color32{254, 254, 254, 255});
    assets.window_v = make_solid_bmp(6, 480, smashset::Color32{254, 254, 254, 255});
    assets.win_corner = make_solid_bmp(12, 12, smashset::Color32{254, 254, 254, 255});
    assets.bg_default = make_solid_bmp(16, 16, smashset::Color32{12, 24, 48, 255});
    assets.bg_tiles[2] = make_solid_bmp(16, 16, smashset::Color32{20, 32, 64, 255});
    assets.menu_fonts[0].load(make_font_sheet(24, 24, smashset::Color32{40, 120, 255, 255}));
    assets.menu_fonts[1].load(make_font_sheet(24, 24, smashset::Color32{255, 60, 60, 255}));
    assets.menu_fonts[2].load(make_font_sheet(24, 24, smashset::Color32{255, 220, 40, 255}));
    assets.menu_fonts[3].load(make_font_sheet(24, 24, smashset::Color32{180, 180, 180, 255}));
    assets.mini_font.load(make_font_sheet(8, 9, smashset::Color32{255, 255, 255, 255}));
    assets.font_m1.load(make_font_sheet(16, 16, smashset::Color32{255, 255, 255, 255}));
    assets.floor_default = make_solid_bmp(36, 48, smashset::Color32{60, 60, 80, 255});
    assets.floor_normal00 = make_solid_bmp(36, 48, smashset::Color32{40, 40, 40, 255});
    assets.floor_keyitem_tile = make_solid_bmp(36, 48, smashset::Color32{17, 170, 17, 255});
    assets.key_item_null_slot = make_solid_bmp(36, 36, smashset::Color32{80, 80, 80, 255});
    assets.key_item_cursor = make_solid_bmp(18, 18, smashset::Color32{255, 255, 40, 255});
    for (std::size_t i = 0; i < smashset::kKeyItemCount; ++i) {
        assets.key_item_icons[i] =
            make_solid_bmp(36, 36, smashset::Color32{80, 160, 220, 255});
        assets.key_item_equipped_icons[i] =
            make_solid_bmp(36, 36, smashset::Color32{40, 80, 110, 255});
    }
    return assets;
}

void advance_idle(smashset::Engine& engine,
                  int ticks,
                  bool p1_connected = false,
                  std::vector<smashset::AudioCommand>* audio_out = nullptr) {
    smashset::InputState idle;
    idle.pads[0].connected = p1_connected;
    for (int i = 0; i < ticks; ++i) {
        engine.tick(idle);
        auto cmds = engine.take_audio_commands();
        if (audio_out != nullptr) {
            audio_out->insert(audio_out->end(), cmds.begin(), cmds.end());
        }
    }
}

void tap_p1_pad(smashset::Engine& engine,
                void (*set_fn)(smashset::PlayerPadInput&),
                bool keep_connected = true,
                std::vector<smashset::AudioCommand>* audio_out = nullptr) {
    smashset::InputState down;
    down.pads[0].connected = keep_connected;
    set_fn(down.pads[0]);
    engine.tick(down);
    auto c1 = engine.take_audio_commands();
    if (audio_out != nullptr) {
        audio_out->insert(audio_out->end(), c1.begin(), c1.end());
    }

    smashset::InputState up;
    up.pads[0].connected = keep_connected;
    engine.tick(up);
    auto c2 = engine.take_audio_commands();
    if (audio_out != nullptr) {
        audio_out->insert(audio_out->end(), c2.begin(), c2.end());
    }
}

[[nodiscard]] bool has_audio_cmd(const std::vector<smashset::AudioCommand>& cmds,
                                 const smashset::AudioCommand& expected) {
    return std::find(cmds.begin(), cmds.end(), expected) != cmds.end();
}

}  // namespace

TEST_CASE("Gamepad START confirms menus without quitting, toggles pause in Trial/VS, and BACK toggles language") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() / "smashset_gamepad_start_lang");
    const auto forever_path = tmp.path / "Save" / "Forever.dat";

    smashset::Engine eng;
    eng.init_synthetic(make_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x12345678U,
                       smashset::Localization{},
                       smashset::default_key_item_set(),
                       tmp.path);
    (void)eng.take_audio_commands();
    advance_idle(eng, 12, true);

    // BACK (lang_toggle) switches EN <-> JA live, emits Pi SFX, and writes Save/Forever.dat.
    std::vector<smashset::AudioCommand> audio;
    tap_p1_pad(eng, [](auto& p) { p.lang_toggle = true; }, true, &audio);
    CHECK(eng.language() == smashset::Language::Japanese);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Pi)));
    REQUIRE(std::filesystem::exists(forever_path));
    const auto cfg_ja = smashset::load_forever_config_from_file(forever_path);
    REQUIRE(cfg_ja.ok());
    CHECK(cfg_ja.value().language == smashset::Language::Japanese);
    tap_p1_pad(eng, [](auto& p) { p.lang_toggle = true; }, true);
    CHECK(eng.language() == smashset::Language::Italian);
    tap_p1_pad(eng, [](auto& p) { p.lang_toggle = true; }, true);
    CHECK(eng.language() == smashset::Language::English);

    // START on Title confirms active item (PLAY -> PlayModeSelect) and NEVER quits.
    tap_p1_pad(eng, [](auto& p) { p.pause = true; }, true);
    CHECK(!eng.quit_requested());
    REQUIRE(eng.current_scene() == smashset::SceneId::PlayModeSelect);
    advance_idle(eng, 12, true);

    // START on PlayModeSelect confirms TRIAL.
    tap_p1_pad(eng, [](auto& p) { p.pause = true; }, true);
    REQUIRE(eng.current_scene() == smashset::SceneId::Trial);
    REQUIRE(eng.trial_session().phase() == smashset::TrialPhase::Playing);

    // START in Trial toggles Pause; once pause menu finishes 10-tick morph, START resumes Playing.
    tap_p1_pad(eng, [](auto& p) { p.pause = true; }, true);
    CHECK(eng.trial_session().phase() == smashset::TrialPhase::PausedAbort);
    advance_idle(eng, 12, true);
    tap_p1_pad(eng, [](auto& p) { p.pause = true; }, true);
    CHECK(eng.trial_session().phase() == smashset::TrialPhase::Playing);

    // Back out to Title, enter VS Game, verify P2 pad START toggles VS pause/resume too.
    tap_p1_pad(eng, [](auto& p) { p.cancel = true; }, true);
    advance_idle(eng, 12, true);
    tap_p1_pad(eng, [](auto& p) { p.down = true; }, true);  // 1 RESTART
    tap_p1_pad(eng, [](auto& p) { p.down = true; }, true);  // 2 EXIT
    tap_p1_pad(eng, [](auto& p) { p.action = true; }, true);
    REQUIRE(eng.current_scene() == smashset::SceneId::PlayModeSelect);
    advance_idle(eng, 12, true);
    tap_p1_pad(eng, [](auto& p) { p.cancel = true; }, true);
    REQUIRE(eng.current_scene() == smashset::SceneId::Title);
    advance_idle(eng, 12, true);
    tap_p1_pad(eng, [](auto& p) { p.down = true; }, true);    // 1 VS
    tap_p1_pad(eng, [](auto& p) { p.action = true; }, true);  // VsMenu
    advance_idle(eng, 12, true);
    tap_p1_pad(eng, [](auto& p) { p.down = true; }, true);    // VS 2P
    tap_p1_pad(eng, [](auto& p) { p.action = true; }, true);  // VS 2P
    REQUIRE(eng.current_scene() == smashset::SceneId::VsSetup);
    advance_idle(eng, 12, true);
    tap_p1_pad(eng, [](auto& p) { p.action = true; }, true);  // VsGame
    REQUIRE(eng.current_scene() == smashset::SceneId::VsGame);
    REQUIRE(eng.vs_session().phase() == smashset::VsPhase::Playing);

    smashset::InputState p2_pause;
    p2_pause.pads[0].connected = true;
    p2_pause.pads[1].connected = true;
    p2_pause.pads[1].pause = true;
    eng.tick(p2_pause);
    advance_idle(eng, 12, true);
    CHECK(eng.vs_session().phase() == smashset::VsPhase::PausedAbort);
    eng.tick(p2_pause);
    advance_idle(eng, 1, true);
    CHECK(eng.vs_session().phase() == smashset::VsPhase::Playing);
}

TEST_CASE("KeyItemScene supports keyboard-free LB/RB/Left/Right slot cycling, A/X equip, and START save exit") {
    smashset::KeyItemSet owned = smashset::default_key_item_set();
    owned.owned_counts[0] = 3;   // Barrier
    owned.owned_counts[1] = 5;   // Recover1

    smashset::Engine eng;
    eng.init_synthetic(make_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x33445566U,
                       smashset::Localization{},
                       owned);
    (void)eng.take_audio_commands();
    advance_idle(eng, 12, true);

    tap_p1_pad(eng, [](auto& p) { p.action = true; }, true);  // -> PlayModeSelect
    advance_idle(eng, 12, true);
    tap_p1_pad(eng, [](auto& p) { p.up = true; }, true);      // 5 EXIT
    tap_p1_pad(eng, [](auto& p) { p.up = true; }, true);      // 4 KEY-ITEM

    // Hold 'A' (action) across entry into KeyItemScene: must NOT falsely assign slot 0 on frame 0!
    {
        smashset::InputState hold_a;
        hold_a.pads[0].connected = true;
        hold_a.pads[0].action = true;
        eng.tick(hold_a);
        REQUIRE(eng.current_scene() == smashset::SceneId::KeyItem);
        CHECK(eng.key_item_set().equipped_slots[0] == -1);
        eng.tick(hold_a);
        CHECK(eng.key_item_set().equipped_slots[0] == -1);
        advance_idle(eng, 1, true);
    }

    CHECK(eng.key_item_cursor() == 0U);
    CHECK(eng.pad_hotbar_slot() == 0U);

    // D-pad Right & LB/RB wrap cleanly across slots 0..7 with SfxId::Select.
    std::vector<smashset::AudioCommand> audio;
    tap_p1_pad(eng, [](auto& p) { p.hotbar_prev = true; }, true, &audio);  // 0 -> 7
    CHECK(eng.pad_hotbar_slot() == 7U);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Select)));

    audio.clear();
    tap_p1_pad(eng, [](auto& p) { p.right = true; }, true, &audio);  // 7 -> 0
    CHECK(eng.pad_hotbar_slot() == 0U);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Select)));

    for (int s = 0; s < 4; ++s) {
        tap_p1_pad(eng, [](auto& p) { p.hotbar_next = true; }, true);
    }
    CHECK(eng.pad_hotbar_slot() == 4U);

    // Press A (action) to assign Barrier (0) to slot 4, then down -> Recover1 (1), X (hotbar_use) -> slot 5.
    audio.clear();
    tap_p1_pad(eng, [](auto& p) { p.action = true; }, true, &audio);
    CHECK(eng.key_item_set().equipped_slots[4] == 0);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Poko)));

    tap_p1_pad(eng, [](auto& p) { p.down = true; }, true);
    CHECK(eng.key_item_cursor() == 1U);
    tap_p1_pad(eng, [](auto& p) { p.hotbar_next = true; }, true);
    CHECK(eng.pad_hotbar_slot() == 5U);

    audio.clear();
    tap_p1_pad(eng, [](auto& p) { p.hotbar_use = true; }, true, &audio);
    CHECK(eng.key_item_set().equipped_slots[5] == 1);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Poko)));

    // Render with connected gamepad shows high-contrast yellow frame around slot 5 (x=330+15+5*36 = 525).
    eng.render();
    CHECK((eng.framebuffer().get_pixel(523, 14) == smashset::Color32{255, 255, 80, 255}));
    CHECK((eng.framebuffer().get_pixel(522, 13) == smashset::Color32{0, 0, 0, 255}));

    // Pressing X again on the same slot unequips Recover1 cleanly.
    tap_p1_pad(eng, [](auto& p) { p.hotbar_use = true; }, true);
    CHECK(eng.key_item_set().equipped_slots[5] == -1);

    // START saves & exits KeyItemScene back to PlayModeSelect.
    tap_p1_pad(eng, [](auto& p) { p.pause = true; }, true);
    CHECK(eng.current_scene() == smashset::SceneId::PlayModeSelect);
}

TEST_CASE("Trial gameplay uses LB/RB and X/RT to cycle & activate hotbar without affecting keyboard-only rendering") {
    smashset::KeyItemSet owned = smashset::default_key_item_set();
    owned.owned_counts[0] = 2;   // Barrier -> slot 0
    owned.owned_counts[1] = 2;   // Recover1 -> slot 4 (tests 15px gap highlight math)
    owned.equipped_slots = {0, -1, -1, -1, 1, -1, -1, -1};

    // Baseline keyboard-only engine: hotbar highlight stays hidden and exact pixels untouched.
    smashset::Engine kb_eng;
    kb_eng.init_synthetic(make_menu_assets(),
                          smashset::default_game_data(),
                          smashset::default_ranking_data(),
                          smashset::default_key_config(),
                          0x778899AAU,
                          smashset::Localization{},
                          owned);
    (void)kb_eng.take_audio_commands();
    advance_idle(kb_eng, 12, false);
    CHECK(!kb_eng.pad_hotbar_cursor_visible());
    {
        smashset::InputState go;
        go.keys[smashset::dik::kReturn] = true;
        kb_eng.tick(go);
        advance_idle(kb_eng, 12, false);
        kb_eng.tick(go);
        advance_idle(kb_eng, 1, false);
    }
    REQUIRE(kb_eng.current_scene() == smashset::SceneId::Trial);
    kb_eng.render();
    CHECK(!kb_eng.pad_hotbar_cursor_visible());
    CHECK((kb_eng.framebuffer().get_pixel(328, 14) != smashset::Color32{255, 255, 80, 255}));

    // Connected gamepad engine: hotbar cursor is visible and LB/RB + hotbar_use work seamlessly.
    smashset::Engine pad_eng;
    pad_eng.init_synthetic(make_menu_assets(),
                           smashset::default_game_data(),
                           smashset::default_ranking_data(),
                           smashset::default_key_config(),
                           0x778899AAU,
                           smashset::Localization{},
                           owned);
    (void)pad_eng.take_audio_commands();
    advance_idle(pad_eng, 12, true);
    CHECK(pad_eng.pad_hotbar_cursor_visible());

    tap_p1_pad(pad_eng, [](auto& p) { p.action = true; }, true);  // PlayModeSelect
    advance_idle(pad_eng, 12, true);
    tap_p1_pad(pad_eng, [](auto& p) { p.action = true; }, true);  // Trial
    REQUIRE(pad_eng.current_scene() == smashset::SceneId::Trial);

    // Park ball cleanly & damage paddle so Recover1 effect is measurable.
    auto& ts = pad_eng.mutable_trial_session();
    ts.mutable_paddle().serve_timer = 0;
    ts.mutable_paddle().sight.visible = false;
    ts.mutable_paddle().life = 3;
    for (auto& b : ts.mutable_balls()) {
        b.x = 180.0;
        b.y = 24.0;
        b.vx = 0.0;
        b.vy = 0.0;
        b.endless_timer = 0;
    }

    // D-pad Left/Right during Trial must NOT shift pad_hotbar_slot().
    tap_p1_pad(pad_eng, [](auto& p) { p.right = true; }, true);
    CHECK(pad_eng.pad_hotbar_slot() == 0U);

    // Activate Barrier in slot 0 via hotbar_use (X / RT).
    tap_p1_pad(pad_eng, [](auto& p) { p.hotbar_use = true; }, true);
    CHECK(ts.paddle().is_gauge_active(smashset::GaugeKind::Barrier));
    CHECK(ts.remaining_charges()[0] == 1);

    // Cycle LB/RB with SfxId::Pi to slot 4 (Recover1), verify yellow highlight border at slot 4 (x=489).
    std::vector<smashset::AudioCommand> audio;
    for (int s = 0; s < 4; ++s) {
        audio.clear();
        tap_p1_pad(pad_eng, [](auto& p) { p.hotbar_next = true; }, true, &audio);
        CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Pi)));
    }
    CHECK(pad_eng.pad_hotbar_slot() == 4U);

    pad_eng.render();
    CHECK((pad_eng.framebuffer().get_pixel(487, 14) == smashset::Color32{255, 255, 80, 255}));
    CHECK((pad_eng.framebuffer().get_pixel(486, 13) == smashset::Color32{0, 0, 0, 255}));

    // Activate Recover1 in slot 4 via hotbar_use.
    tap_p1_pad(pad_eng, [](auto& p) { p.hotbar_use = true; }, true);
    CHECK(ts.paddle().life == 4);
    CHECK(ts.remaining_charges()[1] == 1);

    // Activate smashitem cheat & reuse slot 4: charge stays preserved!
    pad_eng.enable_infinite_items_mode(false);
    tap_p1_pad(pad_eng, [](auto& p) { p.hotbar_use = true; }, true);
    CHECK(ts.paddle().life == 5);
    CHECK(ts.remaining_charges()[1] == 2);
}

namespace {

/// One touch item chord: hold the group button, press a direction, release both.
void chord_p1(smashset::Engine& engine, bool high_group, void (*dir_fn)(smashset::PlayerPadInput&)) {
    smashset::InputState hold;
    hold.pads[0].connected = true;
    hold.pads[0].chord_items = true;
    hold.pads[0].item_group_low = !high_group;
    hold.pads[0].item_group_high = high_group;
    engine.tick(hold);
    smashset::InputState press = hold;
    dir_fn(press.pads[0]);
    engine.tick(press);
    engine.tick(press);  // still held: must not fire twice
    smashset::InputState release;
    release.pads[0].connected = true;
    release.pads[0].chord_items = true;
    engine.tick(release);
    (void)engine.take_audio_commands();
}

void tap_chord_pad(smashset::Engine& engine, void (*set_fn)(smashset::PlayerPadInput&)) {
    smashset::InputState down;
    down.pads[0].connected = true;
    down.pads[0].chord_items = true;
    set_fn(down.pads[0]);
    engine.tick(down);
    smashset::InputState up;
    up.pads[0].connected = true;
    up.pads[0].chord_items = true;
    engine.tick(up);
    (void)engine.take_audio_commands();
}

}  // namespace

TEST_CASE("Touch item chords: group + direction use Key Items 1-8 in Trial without moving the paddle") {
    smashset::KeyItemSet owned = smashset::default_key_item_set();
    owned.owned_counts[0] = 2;  // Barrier -> slot 1 (1-4 + Down)
    owned.owned_counts[1] = 2;  // Recover1 -> slot 5 (5-8 + Down)
    owned.equipped_slots = {0, -1, -1, -1, 1, -1, -1, -1};

    smashset::Engine eng;
    eng.init_synthetic(make_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x778899AAU,
                       smashset::Localization{},
                       owned);
    (void)eng.take_audio_commands();
    for (int i = 0; i < 12; ++i) {
        tap_chord_pad(eng, [](auto&) {});
    }
    // Chord pads pick slots directly: no LB/RB hotbar cursor.
    CHECK(!eng.pad_hotbar_cursor_visible());

    tap_chord_pad(eng, [](auto& p) { p.action = true; });  // PlayModeSelect
    for (int i = 0; i < 12; ++i) {
        tap_chord_pad(eng, [](auto&) {});
    }
    tap_chord_pad(eng, [](auto& p) { p.action = true; });  // Trial
    REQUIRE(eng.current_scene() == smashset::SceneId::Trial);

    auto& ts = eng.mutable_trial_session();
    ts.mutable_paddle().serve_timer = 0;
    ts.mutable_paddle().sight.visible = false;
    ts.mutable_paddle().life = 3;
    for (auto& b : ts.mutable_balls()) {
        b.x = 180.0;
        b.y = 24.0;
        b.vx = 0.0;
        b.vy = 0.0;
        b.endless_timer = 0;
    }

    const double paddle_y = ts.paddle().y;
    chord_p1(eng, false, [](auto& p) { p.down = true; });  // 1-4 + Down = slot 1
    CHECK(ts.paddle().is_gauge_active(smashset::GaugeKind::Barrier));
    CHECK(ts.remaining_charges()[0] == 1);
    CHECK(ts.paddle().y == paddle_y);

    chord_p1(eng, true, [](auto& p) { p.down = true; });  // 5-8 + Down = slot 5
    CHECK(ts.paddle().life == 4);
    CHECK(ts.remaining_charges()[1] == 1);
    CHECK(ts.paddle().y == paddle_y);

    // Empty slots (1-4 + Up = slot 3) do nothing, and the chord does not move the paddle.
    chord_p1(eng, false, [](auto& p) { p.up = true; });
    CHECK(ts.paddle().y == paddle_y);
    CHECK(!eng.pad_hotbar_cursor_visible());
}

TEST_CASE("Touch item chords: group + direction assign the selected Key Item to slots 1-8 in KEY-ITEM") {
    smashset::KeyItemSet owned = smashset::default_key_item_set();
    owned.owned_counts[0] = 3;  // Barrier
    owned.owned_counts[1] = 5;  // Recover1

    smashset::Engine eng;
    eng.init_synthetic(make_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x33445566U,
                       smashset::Localization{},
                       owned);
    (void)eng.take_audio_commands();
    for (int i = 0; i < 12; ++i) {
        tap_chord_pad(eng, [](auto&) {});
    }
    tap_chord_pad(eng, [](auto& p) { p.action = true; });  // PlayModeSelect
    for (int i = 0; i < 12; ++i) {
        tap_chord_pad(eng, [](auto&) {});
    }
    tap_chord_pad(eng, [](auto& p) { p.up = true; });  // EXIT
    tap_chord_pad(eng, [](auto& p) { p.up = true; });  // KEY-ITEM
    tap_chord_pad(eng, [](auto& p) { p.action = true; });
    REQUIRE(eng.current_scene() == smashset::SceneId::KeyItem);
    CHECK(eng.key_item_cursor() == 0U);

    chord_p1(eng, false, [](auto& p) { p.right = true; });  // 1-4 + Right = slot 2
    CHECK(eng.key_item_set().equipped_slots[1] == 0);
    CHECK(eng.key_item_cursor() == 0U);  // the chord did not move the grid cursor

    tap_chord_pad(eng, [](auto& p) { p.down = true; });  // Recover1
    CHECK(eng.key_item_cursor() == 1U);
    chord_p1(eng, true, [](auto& p) { p.left = true; });  // 5-8 + Left = slot 8
    CHECK(eng.key_item_set().equipped_slots[7] == 1);
    CHECK(eng.key_item_slot_icon(7) != nullptr);  // hosts can draw the equipped icon in slot 8
    CHECK(eng.key_item_slot_icon(2) == nullptr);  // slot 3 is empty
    CHECK(eng.pad_hotbar_slot() == 0U);  // no LB/RB-style slot cycling on chord pads
}
