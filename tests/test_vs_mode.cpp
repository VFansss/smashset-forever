#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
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
    smashset::BmpImage img = make_solid_bmp(gw * 8, gh * 12, smashset::Color32{0, 0, 0, 255});
    for (std::uint32_t ch = 0x21U; ch < 0x80U; ++ch) {
        const auto idx = static_cast<std::int32_t>(ch - 0x20U);
        const std::int32_t ox = (idx % 8) * gw;
        const std::int32_t oy = (idx / 8) * gh;
        for (std::int32_t py = 1; py < gh - 1; ++py) {
            for (std::int32_t px = 1; px < gw - 1; ++px) {
                img.pixels[static_cast<std::size_t>((oy + py) * img.width + (ox + px))] = fg;
            }
        }
    }
    return img;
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
    assets.menu_fonts[2].load(make_font_sheet(24, 24, smashset::Color32{255, 220, 40, 255}));
    assets.menu_fonts[3].load(make_font_sheet(24, 24, smashset::Color32{180, 180, 180, 255}));
    assets.mini_font.load(make_font_sheet(8, 9, smashset::Color32{255, 255, 255, 255}));
    assets.font_m1.load(make_font_sheet(14, 16, smashset::Color32{255, 255, 255, 255}));
    return assets;
}

[[nodiscard]] smashset::GameplayAssets make_gp_assets() {
    smashset::GameplayAssets gp;
    gp.loaded = true;
    gp.font_m1.load(make_font_sheet(14, 16, smashset::Color32{255, 255, 255, 255}));
    gp.ball = make_solid_bmp(18, 72, smashset::Color32{220, 230, 255, 255});
    gp.bullet = make_solid_bmp(8, 8, smashset::Color32{255, 255, 80, 255});
    gp.bar_p1_b = make_solid_bmp(36, 48, smashset::Color32{200, 200, 200, 255});
    gp.bar_p1_m = make_solid_bmp(36, 48, smashset::Color32{120, 120, 220, 255});
    gp.bar_p1_f = make_solid_bmp(36, 48, smashset::Color32{200, 200, 200, 255});
    gp.bar_p2_b = make_solid_bmp(36, 48, smashset::Color32{200, 200, 200, 255});
    gp.bar_p2_m = make_solid_bmp(36, 48, smashset::Color32{220, 120, 120, 255});
    gp.bar_p2_f = make_solid_bmp(36, 48, smashset::Color32{200, 200, 200, 255});
    gp.sight_p1 = make_solid_bmp(252, 252, smashset::Color32{255, 255, 0, 255});
    gp.sight_p2 = make_solid_bmp(252, 252, smashset::Color32{255, 100, 255, 255});
    gp.lock_p1 = make_solid_bmp(72, 60, smashset::Color32{255, 0, 0, 255});
    gp.lock_p2 = make_solid_bmp(72, 60, smashset::Color32{255, 0, 0, 255});
    gp.blind = make_solid_bmp(260, 260, smashset::Color32{200, 40, 200, 255});
    gp.pinch = make_solid_bmp(100, 400, smashset::Color32{255, 40, 40, 255});
    gp.stop = make_solid_bmp(50, 70, smashset::Color32{80, 200, 255, 255});
    gp.floor_default = make_solid_bmp(36, 48, smashset::Color32{30, 40, 60, 255});
    gp.floor_life_p1_on = make_solid_bmp(216, 48, smashset::Color32{0, 200, 255, 255});
    gp.floor_life_p1_off = make_solid_bmp(36, 48, smashset::Color32{20, 30, 40, 255});
    gp.floor_life_p2_on = make_solid_bmp(216, 48, smashset::Color32{255, 80, 160, 255});
    gp.floor_life_p2_off = make_solid_bmp(36, 48, smashset::Color32{20, 30, 40, 255});
    gp.slider_p1 = make_solid_bmp(216, 48, smashset::Color32{80, 140, 255, 255});
    gp.slider_p1_barrier = make_solid_bmp(216, 48, smashset::Color32{0, 255, 255, 255});
    gp.slider_p2 = make_solid_bmp(216, 48, smashset::Color32{255, 100, 100, 255});
    gp.slider_p2_barrier = make_solid_bmp(216, 48, smashset::Color32{255, 120, 255, 255});
    gp.block_item_box = make_solid_bmp(36, 60, smashset::Color32{255, 200, 40, 255});
    gp.gauge_base = make_solid_bmp(108, 180, smashset::Color32{40, 40, 40, 255});
    gp.gauge_clipper = make_solid_bmp(108, 180, smashset::Color32{255, 255, 255, 255});
    for (auto* g : {&gp.gauge_barrier,
                    &gp.gauge_machine_gun,
                    &gp.gauge_blind,
                    &gp.gauge_switch,
                    &gp.gauge_stop,
                    &gp.gauge_lock}) {
        *g = make_solid_bmp(108, 180, smashset::Color32{0, 220, 255, 255});
    }
    return gp;
}

void advance(smashset::Engine& eng, const smashset::InputState& in, int count) {
    for (int i = 0; i < count; ++i) {
        eng.tick(in);
        (void)eng.take_audio_commands();
    }
}

void tap(smashset::Engine& eng,
         std::uint8_t dik_code,
         std::vector<smashset::AudioCommand>* audio = nullptr) {
    smashset::InputState down;
    down.keys[dik_code] = true;
    eng.tick(down);
    if (audio != nullptr) {
        auto cmds = eng.take_audio_commands();
        audio->insert(audio->end(), cmds.begin(), cmds.end());
    } else {
        (void)eng.take_audio_commands();
    }
    smashset::InputState up;
    eng.tick(up);
    if (audio != nullptr) {
        auto cmds = eng.take_audio_commands();
        audio->insert(audio->end(), cmds.begin(), cmds.end());
    } else {
        (void)eng.take_audio_commands();
    }
}

void enter_vs_game_with_rule(smashset::Engine& eng, smashset::VsRule rule, bool cpu = false) {
    eng.init_synthetic(make_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x5653474DU);
    eng.set_gameplay_assets(make_gp_assets());
    (void)eng.take_audio_commands();

    smashset::InputState idle;
    advance(eng, idle, 10);
    tap(eng, smashset::dik::kDown);    // VS (1)
    tap(eng, smashset::dik::kReturn);  // VsMenu
    REQUIRE(eng.current_scene() == smashset::SceneId::VsMenu);
    advance(eng, idle, 10);

    if (!cpu) {
        tap(eng, smashset::dik::kDown);
    }
    tap(eng, smashset::dik::kReturn);  // VS 2P or VS CPU
    REQUIRE(eng.current_scene() == smashset::SceneId::VsSetup);
    advance(eng, idle, 10);

    tap(eng, smashset::dik::kDown);    // RULE (1)
    tap(eng, smashset::dik::kReturn);  // VsRule
    REQUIRE(eng.current_scene() == smashset::SceneId::VsRule);
    advance(eng, idle, 10);
    for (std::size_t step = 0; step < static_cast<std::size_t>(rule); ++step) {
        tap(eng, smashset::dik::kDown);
    }
    tap(eng, smashset::dik::kReturn);  // Back to the selected VS setup
    REQUIRE(eng.current_scene() == smashset::SceneId::VsSetup);
    CHECK(eng.vs_rule() == rule);
    advance(eng, idle, 10);

    tap(eng, smashset::dik::kReturn);  // START (0)
    REQUIRE(eng.current_scene() == smashset::SceneId::VsGame);
}

}  // namespace

TEST_CASE("VS CPU serves and plays all five rules deterministically without P2 input") {
    using namespace smashset;
    for (std::size_t i = 0; i < kVsRuleCount; ++i) {
        const auto rule = static_cast<VsRule>(i);
        Engine idle_match;
        Engine input_match;
        enter_vs_game_with_rule(idle_match, rule, true);
        enter_vs_game_with_rule(input_match, rule, true);
        REQUIRE(idle_match.vs_session().has_cpu());
        REQUIRE(input_match.vs_session().has_cpu());

        InputState p2_input;
        p2_input.keys[input_match.key_config().p2.up] = true;
        p2_input.keys[input_match.key_config().p2.action[0]] = true;
        advance(idle_match, {}, 330);
        advance(input_match, p2_input, 330);
        const auto& a = idle_match.vs_session();
        const auto& b = input_match.vs_session();
        CHECK(a.p2_paddle().serve_timer == 0);
        CHECK(a.p2_paddle().y == b.p2_paddle().y);
        CHECK(a.p2_paddle().sight.angle == b.p2_paddle().sight.angle);
        CHECK(a.p2_paddle().life == b.p2_paddle().life);
    }
}

TEST_CASE("VS can forecast a nearby direct ball without anticipating a wall bounce") {
    using namespace smashset;
    Engine eng;
    enter_vs_game_with_rule(eng, VsRule::Normal, true);
    const auto& vs = eng.vs_session();
    Ball ball = vs.balls().front();
    ball.x = 50.0;
    ball.y = 54.0;
    ball.vx = -2.0;
    ball.vy = 0.0;
    REQUIRE(predict_vs_ball(vs, ball, 1, 26, 0).has_value());
    CHECK(!predict_vs_ball(vs, ball, 1, 10, 0).has_value());

    ball.y = 24.0;
    ball.vy = -1.0;
    CHECK(!predict_vs_ball(vs, ball, 1, 26, 0).has_value());
    CHECK(predict_vs_ball(vs, ball, 1, 34, 1).has_value());
}

TEST_CASE("VS CPU fires at an open ball in GUN and evades a harmful item in SURVIVAL") {
    using namespace smashset;
    Engine eng;
    enter_vs_game_with_rule(eng, VsRule::Gun, true);
    advance(eng, {}, 190);
    auto& gun = eng.mutable_vs_session();
    auto& ball = gun.mutable_balls()[1];
    gun.mutable_balls()[0].alive = false;
    gun.mutable_p2_paddle().y = 54.0;
    gun.mutable_p2_paddle().vy = 0.0;
    gun.mutable_p2_paddle().sight.visible = false;
    ball.x = 55.0;
    ball.y = 54.0;
    ball.vx = 0.5;
    ball.vy = 0.0;
    bool shot = false;
    for (int i = 0; i < 36; ++i) {
        advance(eng, {}, 1);
        shot |= !gun.bullets().empty();
    }
    CHECK(shot);
    CHECK(ball.x > 74.0);

    enter_vs_game_with_rule(eng, VsRule::Survival, true);
    advance(eng, {}, 193);
    auto& survival = eng.mutable_vs_session();
    auto& cpu = survival.mutable_p2_paddle();
    cpu.y = 66.0;
    cpu.vy = 0.0;
    const auto life = cpu.life;
    survival.spawn_falling_item_for_test(6, 63.0, 66.0, 0, -1);
    advance(eng, {}, 60);
    CHECK(cpu.life == life);
}

TEST_CASE("VS can expose CPU only and select a difficulty") {
    using namespace smashset;
    Engine eng;
    eng.set_vs_local_available(false);
    eng.init_synthetic(make_menu_assets(), default_game_data(), default_ranking_data(),
                       default_key_config(), 0x5653474DU);
    eng.set_gameplay_assets(make_gp_assets());
    advance(eng, {}, 10);
    tap(eng, dik::kDown);
    tap(eng, dik::kReturn);
    REQUIRE(eng.current_scene() == SceneId::VsMenu);
    advance(eng, {}, 10);
    tap(eng, dik::kDown);
    CHECK(eng.current_cursor() == 1U);  // EXIT is the only row after VS CPU.
    tap(eng, dik::kReturn);
    REQUIRE(eng.current_scene() == SceneId::Title);
    advance(eng, {}, 16);
    tap(eng, dik::kDown);
    tap(eng, dik::kReturn);
    REQUIRE(eng.current_scene() == SceneId::VsMenu);
    advance(eng, {}, 16);
    tap(eng, dik::kReturn);
    REQUIRE(eng.current_scene() == SceneId::VsSetup);
    advance(eng, {}, 10);
    tap(eng, dik::kDown);
    tap(eng, dik::kDown);
    tap(eng, dik::kReturn);
    REQUIRE(eng.current_scene() == SceneId::VsDifficulty);
    CHECK(eng.current_cursor() == 1U);
    advance(eng, {}, 10);
    tap(eng, dik::kDown);
    tap(eng, dik::kReturn);
    REQUIRE(eng.current_scene() == SceneId::VsSetup);
    advance(eng, {}, 10);
    tap(eng, dik::kReturn);
    REQUIRE(eng.current_scene() == SceneId::VsGame);
    CHECK(eng.vs_session().has_cpu());
}

TEST_CASE("VS menu exits through EXIT, Backspace, or controller Back") {
    using namespace smashset;
    Engine eng;
    const auto open_vs = [&] {
        eng.init_synthetic(make_menu_assets(), default_game_data(), default_ranking_data(),
                           default_key_config(), 0x5653474DU);
        advance(eng, {}, 16);
        tap(eng, dik::kDown);
        tap(eng, dik::kReturn);
        REQUIRE(eng.current_scene() == SceneId::VsMenu);
        advance(eng, {}, 16);
    };
    open_vs();
    tap(eng, dik::kUp);  // Wrap from VS CPU to EXIT.
    CHECK(eng.current_cursor() == 2U);
    tap(eng, dik::kReturn);
    CHECK(eng.current_scene() == SceneId::Title);
    open_vs();
    tap(eng, dik::kBackspace);
    CHECK(eng.current_scene() == SceneId::Title);
    open_vs();
    InputState back;
    back.pads[0].cancel = true;
    advance(eng, back, 1);
    CHECK(eng.current_scene() == SceneId::Title);
}

TEST_CASE("BALLOON keeps the CPU from opening its GUN sight") {
    using namespace smashset;
    Engine eng;
    enter_vs_game_with_rule(eng, VsRule::Gun, true);
    advance(eng, {}, 190);
    auto& gun = eng.mutable_vs_session();
    auto& cpu = gun.mutable_p2_paddle();
    cpu.y = 54.0;
    cpu.vy = 0.0;
    cpu.sight.visible = false;
    cpu.gauges[static_cast<std::size_t>(GaugeKind::Blind)].remaining = 120;
    gun.mutable_balls()[0].alive = false;
    auto& ball = gun.mutable_balls()[1];
    ball.x = 55.0;
    ball.y = 54.0;
    ball.vx = 0.5;
    ball.vy = 0.0;
    for (int i = 0; i < 36; ++i) {
        advance(eng, {}, 1);
        CHECK(!cpu.sight.visible);
    }
}

TEST_CASE("VsMenu, VsRule cursor persistence, and NORMAL / SPEED / GUN / SURVIVAL / PANIC mechanics") {
    smashset::Engine eng;
    enter_vs_game_with_rule(eng, smashset::VsRule::Normal);
    eng.render();

    auto& vs = eng.mutable_vs_session();
    REQUIRE(vs.balls().size() == 2U);
    CHECK(vs.balls()[0].owner == 0);
    CHECK(vs.balls()[1].owner == 1);
    CHECK(std::abs(vs.balls()[0].base_speed - (1.5 + 0.00003)) < 1e-9);
    CHECK(std::abs(vs.p2_paddle().sight.angle - smashset::kSightP2CenterAngle) < 1e-9);

    // Verify P2 Sight direction: Down increases angle (+0.04), Up decreases angle (-0.04).
    const double p2_start_ang = vs.p2_paddle().sight.angle;
    smashset::InputState p2_down;
    p2_down.keys[eng.key_config().p2.down] = true;
    advance(eng, p2_down, 1);
    CHECK(vs.p2_paddle().sight.angle > p2_start_ang);

    // Block_ItemBox ignores normal ball and breaks on Smash ball sending items per ball.vx.
    vs.mutable_p1_paddle().serve_timer = 0;
    vs.mutable_p2_paddle().serve_timer = 0;
    vs.spawn_item_box_for_test();
    REQUIRE(!vs.tile(10, 5).stack.empty());
    vs.mutable_balls()[0].x = 138.0;
    vs.mutable_balls()[0].y = 66.0;
    vs.mutable_balls()[0].prev_x = 138.0;
    vs.mutable_balls()[0].prev_y = 66.0;
    vs.mutable_balls()[0].vx = -3.0;
    vs.mutable_balls()[0].vy = 0.0;
    vs.mutable_balls()[0].smash_timer = 0;
    smashset::InputState idle;
    advance(eng, idle, 2);
    CHECK(!vs.tile(10, 5).stack.empty());  // Normal ball does not break ItemBox!

    vs.mutable_balls()[0].x = 138.0;
    vs.mutable_balls()[0].y = 66.0;
    vs.mutable_balls()[0].prev_x = 138.0;
    vs.mutable_balls()[0].prev_y = 66.0;
    vs.mutable_balls()[0].vx = -3.0;
    vs.mutable_balls()[0].vy = 0.0;
    vs.mutable_balls()[0].smash_timer = 50;
    advance(eng, idle, 2);
    CHECK(vs.tile(10, 5).stack.empty());
    REQUIRE(!vs.items().empty());
    CHECK(vs.items().back().dir == 1);  // ball.vx < 0 -> item flies right toward P1 (+1)

    // P2 Sight reflects incoming negative item back toward P1 (vx > 0), and P2 Barrier reflects vx = +6.
    vs.mutable_p2_paddle().sight.visible = true;
    vs.mutable_p2_paddle().sight.angle = smashset::kSightP2CenterAngle;
    vs.mutable_p2_paddle().y = 66.0;
    vs.spawn_falling_item_for_test(7, 13.0, 66.0, 0, -1);
    advance(eng, idle, 3);
    const bool has_p2_reflected = std::any_of(
        vs.items().begin(), vs.items().end(), [](const smashset::FallingItem& it) {
            return it.move_pattern == 11 && it.vx > 0.0 && it.dir == 1;
        });
    CHECK(has_p2_reflected);

    // P1 misses P1's own ball -> 0 damage; P1 misses P2's ball -> -1 damage!
    vs.mutable_p1_paddle().life = 5;
    vs.mutable_p1_paddle().y = 24.0;
    vs.mutable_balls()[0].x = 233.0;
    vs.mutable_balls()[0].y = 90.0;
    vs.mutable_balls()[0].prev_x = 233.0;
    vs.mutable_balls()[0].prev_y = 90.0;
    vs.mutable_balls()[0].vx = 3.0;
    vs.mutable_balls()[0].vy = 0.0;
    advance(eng, idle, 2);
    CHECK(vs.p1_paddle().life == 5);  // Own ball

    vs.mutable_balls()[1].x = 233.0;
    vs.mutable_balls()[1].y = 90.0;
    vs.mutable_balls()[1].prev_x = 233.0;
    vs.mutable_balls()[1].prev_y = 90.0;
    vs.mutable_balls()[1].vx = 3.0;
    vs.mutable_balls()[1].vy = 0.0;
    advance(eng, idle, 2);
    CHECK(vs.p1_paddle().life == 4);  // Opponent ball

    // Simultaneous KO on same frame triggers VsPhase::Draw and increments BOTH p1_wins and p2_wins!
    vs.mutable_p1_paddle().life = 1;
    vs.mutable_p2_paddle().life = 1;
    vs.mutable_p1_paddle().y = 24.0;
    vs.mutable_p2_paddle().y = 24.0;
    vs.mutable_balls()[1].x = 233.0;
    vs.mutable_balls()[1].y = 90.0;
    vs.mutable_balls()[1].prev_x = 233.0;
    vs.mutable_balls()[1].prev_y = 90.0;
    vs.mutable_balls()[1].vx = 3.0;
    vs.mutable_balls()[1].vy = 0.0;
    vs.mutable_balls()[0].x = 19.0;
    vs.mutable_balls()[0].y = 90.0;
    vs.mutable_balls()[0].prev_x = 19.0;
    vs.mutable_balls()[0].prev_y = 90.0;
    vs.mutable_balls()[0].vx = -3.0;
    vs.mutable_balls()[0].vy = 0.0;
    advance(eng, idle, 2);
    CHECK(vs.phase() == smashset::VsPhase::Draw);
    CHECK(eng.vs_p1_wins() == 1);
    CHECK(eng.vs_p2_wins() == 1);
    eng.render();

    // Post-round CONTINUE preserves rule and win tallies.
    advance(eng, idle, 10);
    tap(eng, smashset::dik::kReturn);  // CONTINUE
    CHECK(eng.current_scene() == smashset::SceneId::VsGame);
    CHECK(eng.vs_session().phase() == smashset::VsPhase::Playing);
    CHECK(eng.vs_p1_wins() == 1);
    CHECK(eng.vs_p2_wins() == 1);

    // Pause ESC -> EXIT returns to VsMenu.
    tap(eng, smashset::dik::kEscape);
    advance(eng, idle, 10);
    tap(eng, smashset::dik::kDown);
    tap(eng, smashset::dik::kDown);
    tap(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::VsSetup);

    // SPEED rule: base_speed 2.2, smash_max 8.0, speed 2.0, segments 8.
    enter_vs_game_with_rule(eng, smashset::VsRule::Speed);
    CHECK(std::abs(eng.vs_session().balls()[0].base_speed - (2.2 + 0.00003)) < 1e-9);
    CHECK(std::abs(eng.vs_session().balls()[0].smash_max_speed - 8.0) < 1e-9);
    CHECK(std::abs(eng.vs_session().p1_paddle().speed - 2.0) < 1e-9);
    CHECK(eng.vs_session().p2_paddle().segments == 8);

    // PANIC rule: slider damage launches 3 negative revenge items; non-damage miss launches 1 fast positive item.
    enter_vs_game_with_rule(eng, smashset::VsRule::Panic);
    auto& panic_vs = eng.mutable_vs_session();
    panic_vs.mutable_p1_paddle().serve_timer = 0;
    panic_vs.mutable_p2_paddle().serve_timer = 0;
    panic_vs.mutable_p1_paddle().y = 24.0;
    panic_vs.mutable_balls()[0].x = 233.0;
    panic_vs.mutable_balls()[0].y = 90.0;
    panic_vs.mutable_balls()[0].prev_x = 233.0;
    panic_vs.mutable_balls()[0].prev_y = 90.0;
    panic_vs.mutable_balls()[0].vx = 3.0;
    panic_vs.mutable_balls()[0].vy = 0.0;
    advance(eng, idle, 2);
    REQUIRE(panic_vs.items().size() == 1U);
    CHECK(panic_vs.items()[0].move_pattern == 1);
    CHECK(panic_vs.items()[0].dir == -1);

    // GUN rule: slow heavy balls (0.5, mass 10.0), permanent MachineGun gauge, bullets push balls!
    enter_vs_game_with_rule(eng, smashset::VsRule::Gun);
    REQUIRE(eng.vs_session().balls().size() == 2U);
    CHECK(std::abs(eng.vs_session().balls()[0].base_speed - (0.5 + 0.00003)) < 1e-9);
    CHECK(std::abs(eng.vs_session().balls()[0].mass - 10.0) < 1e-9);
    advance(eng, idle, 180);
    CHECK(eng.vs_session().p1_paddle().is_gauge_active(smashset::GaugeKind::MachineGun));
    CHECK(eng.vs_session().p2_paddle().is_gauge_active(smashset::GaugeKind::MachineGun));
    const std::int32_t mg_rem =
        eng.vs_session().p1_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining;
    advance(eng, idle, 10);
    CHECK(eng.vs_session().p1_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining ==
          mg_rem);  // Gauge never decays in VS GUN!

    // Place P1 ball stationary in front of P1 Sight and fire MachineGun -> bullet impact pushes ball left!
    auto& gun_vs = eng.mutable_vs_session();
    gun_vs.mutable_p1_paddle().y = 66.0;
    gun_vs.mutable_p1_paddle().sight.visible = true;
    gun_vs.mutable_p1_paddle().sight.angle = smashset::kSightP1CenterAngle;
    gun_vs.mutable_balls()[0].x = 215.0;
    gun_vs.mutable_balls()[0].y = 66.0;
    gun_vs.mutable_balls()[0].prev_x = 215.0;
    gun_vs.mutable_balls()[0].prev_y = 66.0;
    gun_vs.mutable_balls()[0].vx = 0.0;
    gun_vs.mutable_balls()[0].vy = 0.0;
    advance(eng, idle, 8);
    CHECK(gun_vs.balls()[0].vx < -0.5);

    // SURVIVAL rule: 0 balls, permanent Lock gauge, center ItemBox fires mirrored symmetric item waves.
    enter_vs_game_with_rule(eng, smashset::VsRule::Survival);
    CHECK(eng.vs_session().balls().empty());
    CHECK(std::abs(eng.vs_session().p1_paddle().speed - 0.85) < 1e-9);
    CHECK(eng.vs_session().p2_paddle().segments == 5);
    REQUIRE(!eng.vs_session().tile(10, 5).stack.empty());
    advance(eng, idle, 180);
    CHECK(eng.vs_session().p1_paddle().is_gauge_active(smashset::GaugeKind::Lock));
    CHECK(eng.vs_session().p2_paddle().is_gauge_active(smashset::GaugeKind::Lock));
    advance(eng, idle, 60);
    const std::int32_t left_items = static_cast<std::int32_t>(std::count_if(
        eng.vs_session().items().begin(),
        eng.vs_session().items().end(),
        [](const smashset::FallingItem& it) { return it.dir == -1; }));
    const std::int32_t right_items = static_cast<std::int32_t>(std::count_if(
        eng.vs_session().items().begin(),
        eng.vs_session().items().end(),
        [](const smashset::FallingItem& it) { return it.dir == 1; }));
    CHECK(left_items >= 1);
    CHECK(left_items == right_items);
    eng.render();
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("Integration check resolves all 7 P2 BMPs and renders KeyConf and VS scenes with original assets") {
    const std::filesystem::path data_root =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles";
    if (!std::filesystem::exists(data_root / "Data" / "BMP")) {
        std::cout << "  [SKIP] _original_gamefiles/Data/BMP not present.\n";
        return;
    }

    smashset::Engine eng;
    eng.init(data_root, 0x13572468U);
    REQUIRE(eng.assets_loaded());

    for (std::string_view rel : {
             "Data/BMP/FontM1.bmp",
             "Data/BMP/Bar_P2B.bmp",
             "Data/BMP/Bar_P2M.bmp",
             "Data/BMP/Bar_P2F.bmp",
             "Data/BMP/SightP2.bmp",
             "Data/BMP/LockP2.bmp",
             "Data/BMP/Block/Floor_LifeP2_ON.bmp",
             "Data/BMP/Block/Slider_P2_Barrier.bmp",
         }) {
        CHECK(eng.resolve_asset(rel).has_value());
    }

    smashset::InputState idle;
    advance(eng, idle, 10);

    // Visit KeyConf and render
    tap(eng, smashset::dik::kDown);
    tap(eng, smashset::dik::kDown);
    tap(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::KeyConf);
    eng.render();
    tap(eng, smashset::dik::kEscape);

    // Visit VsMenu -> VsRule -> VsGame and render
    advance(eng, idle, 10);
    tap(eng, smashset::dik::kDown);
    tap(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::VsMenu);
    advance(eng, idle, 10);
    tap(eng, smashset::dik::kDown);  // VS 2P
    tap(eng, smashset::dik::kReturn);
    REQUIRE(eng.current_scene() == smashset::SceneId::VsSetup);
    eng.render();
    advance(eng, idle, 10);
    tap(eng, smashset::dik::kReturn);
    CHECK(eng.current_scene() == smashset::SceneId::VsGame);
    CHECK(eng.gameplay_assets().bar_p2_b.has_value());
    CHECK(eng.gameplay_assets().sight_p2.has_value());
    CHECK(eng.gameplay_assets().lock_p2.has_value());
    CHECK(eng.gameplay_assets().floor_life_p2_on.has_value());
    CHECK(eng.gameplay_assets().slider_p2_barrier.has_value());
    eng.render();
}
#endif
