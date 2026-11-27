#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

#include "core/audio_events.hpp"
#include "core/bmp_loader.hpp"
#include "core/framebuffer.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "core/key_item_set.hpp"
#include "core/ranking.hpp"
#include "core/stage_patterns.hpp"
#include "game/menu_assets.hpp"
#include "game/trial/gameplay_assets.hpp"
#include "game/trial/stage_generator.hpp"
#include "game/trial/trial_session.hpp"
#include "game/trial/trial_types.hpp"
#include "test_harness.hpp"
#include "translations/localization.hpp"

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

[[nodiscard]] smashset::MenuAssets make_synthetic_menu_assets() {
    smashset::MenuAssets assets;
    assets.bg_default = make_solid_bmp(16, 16, smashset::Color32{16, 24, 40, 255});
    assets.key_item_null_slot = make_solid_bmp(36, 36, smashset::Color32{60, 60, 60, 255});
    for (std::size_t i = 0; i < smashset::kKeyItemCount; ++i) {
        assets.key_item_icons[i] =
            make_solid_bmp(36, 36, smashset::Color32{80, 180, static_cast<std::uint8_t>(60 + i * 5), 255});
        assets.key_item_equipped_icons[i] =
            make_solid_bmp(36, 36, smashset::Color32{30, 80, static_cast<std::uint8_t>(40 + i * 3), 255});
    }
    return assets;
}

[[nodiscard]] smashset::GameplayAssets make_synthetic_gameplay_assets() {
    smashset::GameplayAssets assets;
    assets.loaded = true;
    assets.ball = make_solid_bmp(18, 18 * 4, smashset::Color32{220, 230, 255, 255});
    assets.big_ball = make_solid_bmp(27, 27 * 4, smashset::Color32{255, 230, 120, 255});
    assets.bullet = make_solid_bmp(16, 16, smashset::Color32{255, 255, 80, 255});
    assets.bar_p1_b = make_solid_bmp(36, 36, smashset::Color32{200, 200, 200, 255});
    assets.bar_p1_m = make_solid_bmp(12, 24, smashset::Color32{220, 100, 100, 255});
    assets.bar_p1_f = make_solid_bmp(36, 36, smashset::Color32{200, 200, 200, 255});
    assets.sight_p1 = make_solid_bmp(16, 16, smashset::Color32{255, 255, 0, 255});
    assets.floor_default = make_solid_bmp(36, 48, smashset::Color32{30, 40, 60, 255});
    assets.burn = make_solid_bmp(36, 36, smashset::Color32{20, 10, 10, 255});
    assets.block_default = make_solid_bmp(36, 48, smashset::Color32{120, 160, 220, 255});
    assets.gauge_base = make_solid_bmp(108, 180, smashset::Color32{40, 40, 40, 255});
    assets.gauge_barrier = make_solid_bmp(108, 180, smashset::Color32{0, 220, 255, 255});
    assets.gauge_clipper = make_solid_bmp(108, 180, smashset::Color32{255, 255, 255, 255});
    return assets;
}

[[nodiscard]] std::uint64_t fnv1a_pixels(std::span<const smashset::Color32> pixels) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (const auto& px : pixels) {
        for (const std::uint8_t b : {px.r, px.g, px.b, px.a}) {
            h ^= b;
            h *= 1099511628211ULL;
        }
    }
    return h;
}

[[nodiscard]] bool has_audio_cmd(const std::vector<smashset::AudioCommand>& cmds,
                                 const smashset::AudioCommand& expected) {
    return std::find(cmds.begin(), cmds.end(), expected) != cmds.end();
}

void clear_inner_grid(smashset::TrialSession& session) {
    for (std::int32_t c = 1; c < smashset::kFieldCols - 1; ++c) {
        for (std::int32_t r = 1; r < smashset::kFieldRows - 1; ++r) {
            session.mutable_tile(c, r).stack.clear();
        }
    }
}

struct SessionFixture {
    smashset::MenuAssets menu_assets = make_synthetic_menu_assets();
    smashset::GameplayAssets gp_assets = make_synthetic_gameplay_assets();
    std::vector<smashset::StageStyle> styles = smashset::default_stage_styles();
    smashset::StagePatterns patterns = smashset::default_stage_patterns();
    smashset::RankingData ranking = smashset::default_ranking_data();
    smashset::KeyItemSet key_items = smashset::default_key_item_set();
    smashset::GameData game_data = smashset::default_game_data();
    smashset::KeyConfig key_config = smashset::default_key_config();
    smashset::Localization loc;
    std::optional<smashset::MusicTrack> active_music;
    smashset::KeyStateTracker tracker;
    smashset::TrialSession session;

    void init(std::uint32_t seed = 0xCAFEBABEU) {
        tracker.reset();
        std::vector<smashset::AudioCommand> audio;
        session.init(menu_assets,
                     gp_assets,
                     styles,
                     patterns,
                     ranking,
                     key_items,
                     game_data,
                     loc,
                     false,
                     seed,
                     active_music,
                     audio);
    }

    smashset::TrialUpdateResult step(const smashset::InputState& input,
                                     std::vector<smashset::AudioCommand>* audio_out = nullptr) {
        tracker.update(input.keys);
        std::vector<smashset::AudioCommand> local_audio;
        auto* target = (audio_out != nullptr) ? audio_out : &local_audio;
        smashset::TrialUpdateResult res;
        session.tick(tracker,
                     key_config,
                     menu_assets,
                     gp_assets,
                     styles,
                     patterns,
                     game_data,
                     ranking,
                     key_items,
                     loc,
                     false,
                     active_music,
                     *target,
                     res);
        return res;
    }
};

}  // namespace

TEST_CASE("Isometric projection and polar helpers match verified SmashSet formulas") {
    CHECK(smashset::world_to_screen_x(0.0, 0.0) == 134);
    CHECK(smashset::world_to_screen_y(0.0, 0.0) == -18);
    CHECK(smashset::world_to_screen_x(100.0, 50.0) == 284);
    CHECK(smashset::world_to_screen_y(100.0, 50.0) == 182);

    CHECK(std::abs(smashset::polar_vx(smashset::kSightP1CenterAngle, 2.0) + 2.0) < 1e-9);
    CHECK(std::abs(smashset::polar_vy(smashset::kSightP1CenterAngle, 2.0)) < 1e-9);
}

TEST_CASE("Paddle movement, Sight Type A/B toggle, Lock rejection, and serve launch work 1:1") {
    SessionFixture fix;
    fix.init();
    std::vector<smashset::AudioCommand> audio;

    // During serve_timer > 0, pressing SPACE emits Baw; serving down 180 ticks launches the ball.
    smashset::InputState space_in;
    space_in.keys[smashset::dik::kSpace] = true;
    fix.step(space_in, &audio);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Baw)));
    CHECK(fix.session.paddle().sight.visible);

    smashset::InputState idle;
    for (int t = 1; t < 180; ++t) {
        fix.step(idle, &audio);
    }
    CHECK(fix.session.paddle().serve_timer == 0);
    CHECK(!fix.session.paddle().sight.visible);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Sight)));
    REQUIRE(!fix.session.balls().empty());
    CHECK(std::abs(std::hypot(fix.session.balls()[0].vx, fix.session.balls()[0].vy) - (1.5 * 1.4)) < 0.15);

    // Paddle moves and clamps to [12 + half, 120 - half].
    smashset::InputState up_in;
    up_in.keys[smashset::dik::kUp] = true;
    for (int t = 0; t < 60; ++t) {
        fix.step(up_in);
    }
    const double min_y = 12.0 + fix.session.paddle().half_length();
    CHECK(std::abs(fix.session.paddle().y - min_y) < 1e-6);

    // Type A toggle with SPACE (needs release frame between toggles).
    fix.step(space_in);
    CHECK(fix.session.paddle().sight.visible);
    fix.step(idle);
    fix.step(space_in);
    CHECK(!fix.session.paddle().sight.visible);

    // Type B dual-direction toggle (< 3 hold frames).
    fix.game_data.toggle_sight_type();
    CHECK(fix.game_data.is_sight_type_b());
    fix.step(idle);
    smashset::InputState both_in;
    both_in.keys[smashset::dik::kUp] = true;
    both_in.keys[smashset::dik::kDown] = true;
    fix.step(both_in);
    CHECK(fix.session.paddle().sight.visible);

    // Lock gauge blocks Sight activation and logs/plays ItemLock.
    fix.session.mutable_paddle().sight.visible = false;
    fix.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::Lock)].remaining = 120;
    audio.clear();
    fix.step(idle);
    fix.step(space_in, &audio);
    CHECK(!fix.session.paddle().sight.visible);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::ItemLock)));
}

TEST_CASE("Single-layer vs stacked Normal blocks, Hard blocks, Bombs, MachineGun, and ENDLESS work") {
    SessionFixture fix;
    fix.init();
    clear_inner_grid(fix.session);
    // Keep 1 Marble far away so stage stays in Playing state.
    fix.session.mutable_tile(18, 9).stack.push_back(smashset::make_block_marble(3, 0.0));
    fix.session.mutable_paddle().serve_timer = 0;
    fix.session.mutable_paddle().sight.visible = false;

    // 1. Single-layer Normal block pierces without bouncing vx.
    fix.session.mutable_tile(8, 5).stack.push_back(smashset::make_block_normal(0, 0, 0.0));
    auto& b0 = fix.session.mutable_balls()[0];
    b0.x = 9.0 * 12.0 + b0.radius + 0.5;
    b0.y = 5.0 * 12.0 + 6.0;
    b0.prev_x = b0.x;
    b0.prev_y = b0.y;
    b0.vx = -2.0;
    b0.vy = 0.0;

    smashset::InputState idle;
    for (int t = 0; t < 3; ++t) {
        fix.step(idle);
    }
    CHECK(fix.session.tile(8, 5).stack.empty());
    CHECK(b0.vx < 0.0);

    // 2. Stacked Normal blocks (2 high): unsmashed hit breaks bottom layer 0, reflects vx, leaves top!
    fix.session.mutable_tile(6, 5).stack.push_back(smashset::make_block_normal(0, 0, 0.0));
    fix.session.mutable_tile(6, 5).stack.push_back(smashset::make_block_normal(0, 0, 12.0));
    b0.smash_timer = 0;
    b0.x = 7.0 * 12.0 + b0.radius + 0.5;
    b0.y = 5.0 * 12.0 + 6.0;
    b0.prev_x = b0.x;
    b0.prev_y = b0.y;
    b0.vx = -2.0;
    b0.vy = 0.0;
    for (int t = 0; t < 3; ++t) {
        fix.step(idle);
    }
    CHECK(fix.session.tile(6, 5).stack.size() == 1U);
    CHECK(b0.vx > 0.0);

    // 3. Hard block (id=1, max_hp=2) survives 1 hit and breaks on 2nd.
    fix.session.mutable_tile(10, 5).stack.push_back(smashset::make_block_hard(1, 0.0));
    b0.x = 11.0 * 12.0 + b0.radius + 0.5;
    b0.y = 5.0 * 12.0 + 6.0;
    b0.prev_x = b0.x;
    b0.prev_y = b0.y;
    b0.vx = -2.0;
    b0.vy = 0.0;
    for (int t = 0; t < 3; ++t) {
        fix.step(idle);
    }
    REQUIRE(fix.session.tile(10, 5).stack.size() == 1U);
    CHECK(fix.session.tile(10, 5).stack[0].hp_index == 0);
    b0.x = 11.0 * 12.0 + b0.radius + 0.5;
    b0.prev_x = b0.x;
    b0.vx = -2.0;
    for (int t = 0; t < 3; ++t) {
        fix.step(idle);
    }
    CHECK(fix.session.tile(10, 5).stack.empty());

    // 4. Bomb 5x5 blast burns floor & starts 30-frame chain fuse on adjacent Bomb.
    smashset::TrialRng local_rng(1U);
    fix.session.mutable_tile(4, 3).stack.push_back(smashset::make_block_normal(0, 0, 0.0));
    fix.session.mutable_tile(6, 4).stack.push_back(smashset::make_block_bomb(local_rng, 0.0));
    std::vector<smashset::AudioCommand> bomb_audio;
    fix.session.explode_at_for_test(5, 3, fix.loc, bomb_audio);
    CHECK(fix.session.tile(4, 3).stack.empty());
    CHECK(fix.session.tile(4, 3).floor.burned);
    REQUIRE(fix.session.tile(6, 4).stack.size() == 1U);
    CHECK(fix.session.tile(6, 4).stack[0].fuse_timer == 30);

    b0.x = 150.0;
    b0.y = 24.0;
    b0.prev_x = b0.x;
    b0.prev_y = b0.y;
    b0.vx = 0.0;
    b0.vy = 0.0;
    for (int t = 0; t < 31; ++t) {
        fix.step(idle, &bomb_audio);
    }
    CHECK(fix.session.tile(6, 4).stack.empty());
    CHECK(fix.session.tile(7, 4).floor.burned);

    // 5. MachineGun 3-frame fire interval & Smash trail particles.
    fix.session.mutable_paddle().sight.visible = true;
    fix.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining = 60;
    fix.session.mutable_paddle().mg_fire_tick = 0;
    std::vector<smashset::AudioCommand> mg_audio;
    for (int t = 0; t < 3; ++t) {
        fix.step(idle, &mg_audio);
    }
    CHECK(fix.session.bullets().size() == 1U);
    CHECK(has_audio_cmd(mg_audio, smashset::AudioCommand::play_sfx(smashset::SfxId::MachineGun)));

    // 6. ENDLESS timer emits Pi warnings at 900/960/1020 and blasts at 1080.
    fix.session.mutable_paddle().sight.visible = false;
    b0.x = 150.0;
    b0.y = 30.0;
    b0.prev_x = b0.x;
    b0.prev_y = b0.y;
    b0.vx = 0.0;
    b0.vy = 0.0;
    b0.endless_timer = 899;
    std::vector<smashset::AudioCommand> end_audio;
    fix.step(idle, &end_audio);
    CHECK(has_audio_cmd(end_audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Pi)));
    b0.endless_timer = 1079;
    end_audio.clear();
    fix.step(idle, &end_audio);
    CHECK(has_audio_cmd(end_audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Break1)));
    CHECK(std::hypot(b0.vx, b0.vy) > b0.base_speed * 2.5);
}

TEST_CASE("Life loss triggers Pinch at 1 life, GameOver at 0, and StagePass/BallBomb behave 1:1") {
    SessionFixture fix;
    fix.key_items.owned_counts[15] = 2;
    fix.key_items.equipped_slots[0] = 15;  // StagePass
    fix.key_items.owned_counts[18] = 3;
    fix.key_items.equipped_slots[1] = 18;  // BallBomb
    fix.init();
    fix.session.mutable_paddle().serve_timer = 0;
    fix.session.mutable_paddle().sight.visible = false;

    // Place a Normal block under active ball and fire BallBomb via hotbar slot 2 (key '2').
    fix.session.mutable_tile(10, 5).stack.push_back(smashset::make_block_normal(0, 0, 0.0));
    auto& b0 = fix.session.mutable_balls()[0];
    b0.x = 10.0 * 12.0 + 6.0;
    b0.y = 5.0 * 12.0 + 6.0;
    b0.prev_x = b0.x;
    b0.prev_y = b0.y;
    b0.vx = 0.0;
    b0.vy = 0.0;
    const std::int32_t score_before_bb = fix.session.score();
    smashset::InputState key2;
    key2.keys[smashset::dik::k2] = true;
    fix.step(key2);
    CHECK(fix.session.remaining_charges()[18] == 2);
    CHECK(fix.session.tile(10, 5).stack.empty());
    CHECK(fix.session.score() > score_before_bb);

    // StagePass clears remaining marbles on Stage 1, sets drop lockout to 2, and advances to Stage 2.
    smashset::InputState key1;
    key1.keys[smashset::dik::k1] = true;
    fix.step(key1);
    CHECK(fix.session.current_stage() == 2);
    CHECK(fix.session.remaining_charges()[15] == 1);
    CHECK(fix.session.key_item_drop_lockout() == 1);

    // StagePass on boss stage 10 fails with Baw and preserves charge.
    fix.session.jump_to_stage_for_test(
        10, fix.gp_assets, fix.styles, fix.patterns, fix.key_items, fix.loc);
    smashset::InputState idle;
    fix.step(idle);
    std::vector<smashset::AudioCommand> audio;
    fix.step(key1, &audio);
    CHECK(fix.session.current_stage() == 10);
    CHECK(fix.session.remaining_charges()[15] == 1);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Baw)));

    // Back-wall misses reduce life -> 1 (Pinch SFX) -> 0 (GameOver).
    fix.session.mutable_paddle().serve_timer = 0;
    fix.session.mutable_paddle().y = 20.0;
    fix.session.mutable_paddle().life = 2;
    auto& b10 = fix.session.mutable_balls()[0];
    b10.x = 240.0 - b10.radius - 0.5;
    b10.y = 100.0;
    b10.prev_x = b10.x;
    b10.prev_y = b10.y;
    b10.vx = 3.0;
    b10.vy = 0.0;
    audio.clear();
    fix.step(idle, &audio);
    CHECK(fix.session.paddle().life == 1);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Pinch)));

    b10.x = 240.0 - b10.radius - 0.5;
    b10.y = 100.0;
    b10.prev_x = b10.x;
    b10.prev_y = b10.y;
    b10.vx = 3.0;
    b10.vy = 0.0;
    fix.step(idle, &audio);
    CHECK(fix.session.paddle().life == 0);
    CHECK(fix.session.phase() == smashset::TrialPhase::GameOver);
}

TEST_CASE("TrialSession::render is deterministic and renders clipped status gauges cleanly") {
    SessionFixture a;
    SessionFixture b;
    a.init(0x7777U);
    b.init(0x7777U);

    smashset::Framebuffer fb_a(640, 480);
    smashset::Framebuffer fb_b(640, 480);

    a.session.render(fb_a, a.menu_assets, a.gp_assets, a.game_data, a.key_items, nullptr);
    b.session.render(fb_b, b.menu_assets, b.gp_assets, b.game_data, b.key_items, nullptr);
    const std::uint64_t hash_base = fnv1a_pixels(fb_a.pixels());
    CHECK(hash_base == fnv1a_pixels(fb_b.pixels()));

    // Activating Barrier gauge triggers blit_gauge_clipped and changes rendered pixels.
    a.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::Barrier)].remaining = 900;
    a.session.mutable_paddle().active_gauge_order.push_back(smashset::GaugeKind::Barrier);
    a.session.render(fb_a, a.menu_assets, a.gp_assets, a.game_data, a.key_items, nullptr);
    CHECK(fnv1a_pixels(fb_a.pixels()) != hash_base);
}

TEST_CASE("Pause menu pauses simulation and BGM, resumes on CONTINUE or ESC, and supports RESTART/EXIT") {
    SessionFixture fix;
    fix.init();
    fix.session.mutable_paddle().serve_timer = 0;
    auto& b0 = fix.session.mutable_balls()[0];
    b0.x = 160.0;
    b0.y = 48.0;
    b0.vx = -1.5;
    b0.vy = 0.0;

    smashset::InputState idle;
    fix.step(idle);
    const double paused_ball_x = fix.session.balls()[0].x;
    const std::int32_t paused_timer = fix.session.stage_timer();
    const std::int32_t paused_scene_ticks = fix.session.scene_ticks();
    REQUIRE(fix.active_music == smashset::MusicTrack::Bgm1);

    // Press ESC -> enters PausedAbort and stops BGM.
    smashset::InputState esc;
    esc.keys[smashset::dik::kEscape] = true;
    std::vector<smashset::AudioCommand> audio;
    fix.step(esc, &audio);
    CHECK(fix.session.phase() == smashset::TrialPhase::PausedAbort);
    CHECK(!fix.active_music.has_value());
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::stop_music()));

    // Wait 12 ticks while paused -> ball, timer, and scene_ticks stay frozen.
    for (int t = 0; t < 12; ++t) {
        fix.step(idle);
    }
    CHECK(fix.session.end_menu().is_open());
    CHECK(std::abs(fix.session.balls()[0].x - paused_ball_x) < 1e-9);
    CHECK(fix.session.stage_timer() == paused_timer);
    CHECK(fix.session.scene_ticks() == paused_scene_ticks);

    // Press Return on index 0 (CONTINUE) -> resumes Playing and restores BGM.
    smashset::InputState ret;
    ret.keys[smashset::dik::kReturn] = true;
    audio.clear();
    fix.step(ret, &audio);
    CHECK(fix.session.phase() == smashset::TrialPhase::Playing);
    CHECK(fix.active_music == smashset::MusicTrack::Bgm1);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_music(smashset::MusicTrack::Bgm1, true)));

    // Pause a second time and resume via ESC instead of CONTINUE.
    fix.step(idle);
    fix.step(esc);
    CHECK(fix.session.phase() == smashset::TrialPhase::PausedAbort);
    for (int t = 0; t < 12; ++t) {
        fix.step(idle);
    }
    audio.clear();
    fix.step(esc, &audio);
    CHECK(fix.session.phase() == smashset::TrialPhase::Playing);
    CHECK(fix.active_music == smashset::MusicTrack::Bgm1);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_music(smashset::MusicTrack::Bgm1, true)));

    // Advance one playing frame -> ball moves and timer decrements cleanly.
    const double x_before = fix.session.balls()[0].x;
    const std::int32_t timer_before = fix.session.stage_timer();
    fix.step(idle);
    CHECK(fix.session.balls()[0].x != x_before);
    CHECK(fix.session.stage_timer() == timer_before - 1);

    // Verify RESTART (index 1) and EXIT (index 2) still function from pause menu.
    fix.step(esc);
    for (int t = 0; t < 12; ++t) {
        fix.step(idle);
    }
    smashset::InputState down;
    down.keys[smashset::dik::kDown] = true;
    fix.step(down);
    const auto restart_res = fix.step(ret);
    CHECK(restart_res.restarted);
    CHECK(fix.session.phase() == smashset::TrialPhase::Playing);
    CHECK(fix.session.paddle().serve_timer == 180);

    fix.step(idle);
    fix.step(esc);
    for (int t = 0; t < 12; ++t) {
        fix.step(idle);
    }
    fix.step(down);
    fix.step(idle);
    fix.step(down);
    const auto exit_res = fix.step(ret);
    CHECK(exit_res.request_exit);
}

TEST_CASE("Trial stage clear stops previous BGM cleanly before restarting next track at tick 280") {
    SessionFixture fix;
    fix.game_data.bgm_enabled = true;
    fix.init();
    CHECK(fix.active_music == smashset::MusicTrack::Bgm1);

    // Destroy all marbles and non-marble blocks on Stage 1 so clear fires cleanly.
    for (std::int32_t c = 1; c < smashset::kFieldCols - 1; ++c) {
        for (std::int32_t r = 1; r < smashset::kFieldRows - 1; ++r) {
            fix.session.mutable_tile(c, r).stack.clear();
        }
    }

    smashset::InputState idle;
    std::vector<smashset::AudioCommand> audio;
    fix.step(idle, &audio);

    CHECK(fix.session.current_stage() == 2);
    CHECK(fix.session.scene_ticks() == 0);
    CHECK(!fix.active_music.has_value());
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::stop_music()));
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Clear)));

    // Keep Stage 2 uncleared while verifying silence during ReadyGo/Clear delay (ticks 1..279).
    if (fix.session.remaining_marble_count() == 0) {
        fix.session.mutable_tile(5, 5).stack.push_back(smashset::make_block_marble(0, 0.0));
    }

    audio.clear();
    for (int t = 1; t <= 279; ++t) {
        fix.step(idle, &audio);
    }
    CHECK(fix.session.scene_ticks() == 279);
    CHECK(!fix.active_music.has_value());
    const bool restarted_early = std::any_of(
        audio.begin(), audio.end(), [](const smashset::AudioCommand& cmd) {
            return cmd.type == smashset::AudioCommandType::PlayMusic;
        });
    CHECK(!restarted_early);

    // On tick 280, Bgm1 restarts fresh from scratch.
    audio.clear();
    fix.step(idle, &audio);
    CHECK(fix.session.scene_ticks() == 280);
    CHECK(fix.active_music == smashset::MusicTrack::Bgm1);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_music(smashset::MusicTrack::Bgm1, true)));
}


