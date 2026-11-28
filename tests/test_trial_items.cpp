#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/audio_events.hpp"
#include "core/bmp_loader.hpp"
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

[[nodiscard]] bool has_audio_cmd(const std::vector<smashset::AudioCommand>& cmds,
                                 const smashset::AudioCommand& expected) {
    return std::find(cmds.begin(), cmds.end(), expected) != cmds.end();
}

struct ItemsFixture {
    smashset::MenuAssets menu_assets;
    smashset::GameplayAssets gp_assets;
    std::vector<smashset::StageStyle> styles = smashset::default_stage_styles();
    smashset::StagePatterns patterns = smashset::default_stage_patterns();
    smashset::RankingData ranking = smashset::default_ranking_data();
    smashset::KeyItemSet key_items = smashset::default_key_item_set();
    smashset::GameData game_data = smashset::default_game_data();
    smashset::KeyConfig key_config = smashset::default_key_config();
    smashset::Localization loc;
    std::optional<smashset::MusicTrack> active_music;
    smashset::TrialSession session;
    smashset::KeyStateTracker tracker;

    ItemsFixture() {
        menu_assets.bg_default = make_solid_bmp(16, 16, smashset::Color32{10, 10, 20, 255});
        gp_assets.loaded = true;
        gp_assets.ball = make_solid_bmp(18, 72, smashset::Color32{255, 255, 255, 255});
        gp_assets.big_ball = make_solid_bmp(27, 108, smashset::Color32{255, 255, 100, 255});
    }

    void init(std::uint32_t seed = 0x11223344U) {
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

    void step(const smashset::InputState& in, std::vector<smashset::AudioCommand>* audio_out = nullptr) {
        tracker.update(in.keys);
        std::vector<smashset::AudioCommand> local;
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
                     audio_out != nullptr ? *audio_out : local,
                     res);
    }

    void freeze_ball() {
        session.mutable_paddle().serve_timer = 0;
        session.mutable_paddle().sight.visible = false;
        for (auto& b : session.mutable_balls()) {
            b.x = 150.0;
            b.y = 30.0;
            b.prev_x = b.x;
            b.prev_y = b.y;
            b.vx = 0.0;
            b.vy = 0.0;
            b.endless_timer = 0;
        }
    }
};

}  // namespace

TEST_CASE("All 15 falling items apply exact effects, bounds, and gauges") {
    ItemsFixture fix;
    fix.init();
    fix.freeze_ball();
    smashset::InputState idle;

    auto catch_item = [&](std::int32_t id, std::vector<smashset::AudioCommand>* audio = nullptr) {
        fix.freeze_ball();
        fix.session.spawn_falling_item_for_test(id, 235.0, fix.session.paddle().y, 0, 1);
        fix.step(idle, audio);
    };

    std::vector<smashset::AudioCommand> audio;
    catch_item(0, &audio);
    CHECK(fix.session.paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::Barrier)].remaining == 1440);

    fix.session.mutable_paddle().life = 3;
    catch_item(1);
    CHECK(fix.session.paddle().life == 4);
    catch_item(2);
    CHECK(fix.session.paddle().life == 7);

    // Quick / Slow clamping [0.2, 10.0].
    fix.session.mutable_paddle().speed = 9.9;
    catch_item(3);
    CHECK(std::abs(fix.session.paddle().speed - 10.0) < 1e-9);
    fix.session.mutable_paddle().speed = 0.25;
    catch_item(9);
    CHECK(std::abs(fix.session.paddle().speed - 0.2) < 1e-9);

    // Long / Short clamping [0, 12].
    fix.session.mutable_paddle().segments = 12;
    catch_item(4);
    CHECK(fix.session.paddle().segments == 12);
    fix.session.mutable_paddle().segments = 0;
    catch_item(10);
    CHECK(fix.session.paddle().segments == 0);

    catch_item(5);
    CHECK(fix.session.paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining == 480);

    fix.session.mutable_paddle().life = 6;
    catch_item(7);
    CHECK(fix.session.paddle().life == 5);
    catch_item(8);
    CHECK(fix.session.paddle().life == 2);

    catch_item(11);
    CHECK(fix.session.paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::Blind)].remaining == 660);

    // Switch swaps Up/Down keys cleanly.
    catch_item(12);
    CHECK(fix.session.paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::Switch)].remaining == 480);
    const double y_before_switch = fix.session.paddle().y;
    smashset::InputState up_in;
    up_in.keys[smashset::dik::kUp] = true;
    fix.step(up_in);
    CHECK(fix.session.paddle().y > y_before_switch);  // Up moves downward when Switched!

    // Stop freezes paddle acceleration cleanly.
    catch_item(13);
    CHECK(fix.session.paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::Stop)].remaining == 240);
    fix.session.mutable_paddle().vy = 0.0;
    const double y_stop = fix.session.paddle().y;
    smashset::InputState down_in;
    down_in.keys[smashset::dik::kDown] = true;
    fix.step(down_in);
    CHECK(std::abs(fix.session.paddle().y - y_stop) < 1e-9);

    catch_item(14);
    CHECK(fix.session.paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::Lock)].remaining == 600);

    // Death kills P1 and ends the session.
    catch_item(6);
    CHECK(fix.session.paddle().life == 0);
    CHECK(fix.session.phase() == smashset::TrialPhase::GameOver);
}

TEST_CASE("Sight item reflection, Barrier backline reflection, ItemMiss, and Shield KeyItems work") {
    ItemsFixture fix;
    fix.init();
    fix.freeze_ball();
    smashset::InputState idle;

    // 1. Sight reflection redirects item toward left at speed 6.0 and consumes Sight.
    fix.session.mutable_paddle().sight.visible = true;
    fix.session.mutable_paddle().sight.angle = smashset::kSightP1CenterAngle;
    fix.session.spawn_falling_item_for_test(10, 235.0, fix.session.paddle().y, 0, 1);
    std::vector<smashset::AudioCommand> audio;
    fix.step(idle, &audio);
    CHECK(!fix.session.paddle().sight.visible);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Reflection)));
    REQUIRE(fix.session.items().size() == 1U);
    CHECK(fix.session.items()[0].vx < -5.5);

    // 2. Barrier back-line reflection bounces items missed by the paddle.
    fix.freeze_ball();
    fix.session.mutable_paddle().y = 20.0;
    fix.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::Barrier)].remaining = 500;
    fix.session.spawn_falling_item_for_test(7, 235.0, 96.0, 0, 1);
    audio.clear();
    fix.step(idle, &audio);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Barrier)));
    REQUIRE(fix.session.items().size() >= 2U);
    CHECK(std::abs(fix.session.items().back().vx + 6.0) < 1e-9);

    // 3. Shield KeyItem 6 (DeathShield) auto-reflects item_id 6 and consumes 1 charge.
    fix.key_items.owned_counts[6] = 2;
    fix.key_items.equipped_slots[0] = 6;
    fix.init();
    fix.freeze_ball();
    fix.session.spawn_falling_item_for_test(6, 235.0, fix.session.paddle().y, 0, 1);
    audio.clear();
    fix.step(idle, &audio);
    CHECK(fix.session.phase() == smashset::TrialPhase::Playing);
    CHECK(fix.session.paddle().life == 5);
    CHECK(fix.session.remaining_charges()[6] == 1);
    CHECK(has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::KeyItemReflection)));
    REQUIRE(fix.session.items().size() == 1U);
    CHECK(fix.session.items()[0].vx < -5.5);

    // 4. ItemMiss passive (22) evades ~1/3 of negative items caught directly.
    fix.key_items = smashset::default_key_item_set();
    fix.key_items.owned_counts[22] = 1;
    fix.key_items.equipped_slots[0] = 22;
    fix.init(0x98765U);
    int miss_sfx_count = 0;
    for (int trial = 0; trial < 30; ++trial) {
        fix.freeze_ball();
        fix.session.mutable_paddle().life = 9;
        fix.session.spawn_falling_item_for_test(7, 235.0, fix.session.paddle().y, 0, 1);
        audio.clear();
        fix.step(idle, &audio);
        if (has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Miss))) {
            ++miss_sfx_count;
        }
    }
    CHECK(miss_sfx_count > 0);
    CHECK(miss_sfx_count < 30);
}

TEST_CASE("Hotbar keys 1-8 and passive KeyItems BigBall, 2ndBall, SlowBall, BallMiss work") {
    ItemsFixture fix;
    fix.key_items.owned_counts[0] = 2;
    fix.key_items.owned_counts[1] = 2;
    fix.key_items.owned_counts[2] = 2;
    fix.key_items.owned_counts[3] = 2;
    fix.key_items.owned_counts[4] = 2;
    fix.key_items.owned_counts[5] = 2;
    fix.key_items.owned_counts[16] = 2;  // Init
    fix.key_items.owned_counts[17] = 2;  // Clean
    fix.key_items.equipped_slots = {0, 1, 2, 3, 4, 5, 16, 17};
    fix.init();
    fix.freeze_ball();

    auto tap_slot = [&](std::uint8_t dik_code) {
        smashset::InputState in;
        in.keys[dik_code] = true;
        fix.step(in);
        smashset::InputState idle;
        fix.step(idle);
    };

    fix.session.mutable_paddle().life = 2;
    tap_slot(smashset::dik::k2);  // Recover1 -> 3
    CHECK(fix.session.paddle().life == 3);
    tap_slot(smashset::dik::k3);  // Recover3 -> 6
    CHECK(fix.session.paddle().life == 6);
    tap_slot(smashset::dik::k1);  // Barrier
    tap_slot(smashset::dik::k6);  // MachineGun
    CHECK(fix.session.paddle().is_gauge_active(smashset::GaugeKind::Barrier));
    CHECK(fix.session.paddle().is_gauge_active(smashset::GaugeKind::MachineGun));
    tap_slot(smashset::dik::k8);  // Clean clears active gauges
    CHECK(!fix.session.paddle().is_gauge_active(smashset::GaugeKind::Barrier));
    CHECK(!fix.session.paddle().is_gauge_active(smashset::GaugeKind::MachineGun));

    const double base_spd = fix.session.paddle().speed;
    const std::int32_t base_seg = fix.session.paddle().segments;
    tap_slot(smashset::dik::k4);  // Quick
    tap_slot(smashset::dik::k5);  // Long
    CHECK(fix.session.paddle().speed > base_spd);
    CHECK(fix.session.paddle().segments == base_seg + 1);
    tap_slot(smashset::dik::k7);  // Init restores 6, 5, 0.7
    CHECK(fix.session.paddle().segments == 6);
    CHECK(fix.session.paddle().life == 5);
    CHECK(std::abs(fix.session.paddle().speed - 0.7) < 1e-9);

    // Passives: BigBall (23), 2ndBall (24), SlowBall (25), BallMiss (21).
    fix.key_items = smashset::default_key_item_set();
    fix.key_items.owned_counts[23] = 1;
    fix.key_items.owned_counts[24] = 1;
    fix.key_items.owned_counts[25] = 1;
    fix.key_items.owned_counts[21] = 1;
    fix.key_items.equipped_slots = {23, 24, 25, 21, -1, -1, -1, -1};
    fix.init();
    REQUIRE(fix.session.balls().size() == 2U);
    CHECK(fix.session.balls()[0].is_big);
    CHECK(fix.session.balls()[0].radius > 7.0);
    CHECK(fix.session.balls()[1].owner == 0);

    fix.freeze_ball();
    const double initial_ball_spd = fix.session.balls()[0].base_speed;
    smashset::InputState idle;
    fix.step(idle);
    const double slow_delta = fix.session.balls()[0].base_speed - initial_ball_spd;
    CHECK(std::abs(slow_delta - 0.000018) < 1e-9);

    int ball_miss_hits = 0;
    std::vector<smashset::AudioCommand> b_audio;
    for (int t = 0; t < 24; ++t) {
        fix.session.mutable_paddle().y = 20.0;
        auto& b0 = fix.session.mutable_balls()[0];
        b0.x = 240.0 - b0.radius - 0.5;
        b0.y = 100.0;
        b0.prev_x = b0.x;
        b0.prev_y = b0.y;
        b0.vx = 3.0;
        b0.vy = 0.0;
        fix.session.mutable_paddle().life = 9;
        b_audio.clear();
        fix.step(idle, &b_audio);
        if (has_audio_cmd(b_audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Miss))) {
            ++ball_miss_hits;
        }
    }
    CHECK(ball_miss_hits > 0);
}

TEST_CASE("BallBomb KeyItem detonates around the ball and plays the Bomb1 explosion sound") {
    ItemsFixture fix;
    fix.key_items.owned_counts[18] = 1;  // BallBomb
    fix.key_items.equipped_slots = {18, -1, -1, -1, -1, -1, -1, -1};
    fix.init();
    fix.freeze_ball();

    std::vector<smashset::AudioCommand> audio;
    smashset::InputState press;
    press.keys[smashset::dik::k1] = true;
    fix.step(press, &audio);
    const auto bomb1 = std::count(audio.begin(), audio.end(), smashset::AudioCommand::play_sfx(smashset::SfxId::Bomb1));
    CHECK(bomb1 == 1);
    CHECK(!has_audio_cmd(audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Baw)));
}

TEST_CASE("Hidden KeyItem milestones 500k, 1M, Goki clear, and TIME OVER -1800 work") {
    ItemsFixture fix;
    fix.init();
    fix.session.jump_to_stage_for_test(
        149, fix.gp_assets, fix.styles, fix.patterns, fix.key_items, fix.loc);
    fix.freeze_ball();
    for (std::int32_t c = 1; c < smashset::kFieldCols - 1; ++c) {
        for (std::int32_t r = 1; r < smashset::kFieldRows - 1; ++r) {
            fix.session.mutable_tile(c, r).stack.clear();
        }
    }
    fix.session.mutable_tile(18, 9).stack.push_back(smashset::make_block_marble(3, 0.0));
    for (int i = 0; i < 550; ++i) {
        fix.session.mutable_tile(5, 5).stack.push_back(smashset::make_block_normal(0, 0, 0.0));
    }

    std::vector<smashset::AudioCommand> audio;
    fix.session.explode_at_for_test(5, 5, fix.loc, audio);
    CHECK(fix.session.score() >= 500000);

    smashset::InputState idle;
    fix.session.mutable_paddle().y = 66.0;
    fix.step(idle);
    CHECK(fix.session.active_key_item_pickup_count() == 1);
    for (int t = 0; t < 230 && fix.session.active_key_item_pickup_count() > 0; ++t) {
        fix.freeze_ball();
        fix.step(idle);
    }
    CHECK(fix.key_items.hidden_barrier_found[2] == 1U);

    // Now push score past 1,000,000 for Recover3 hidden slot 2.
    for (int i = 0; i < 550; ++i) {
        fix.session.mutable_tile(5, 5).stack.push_back(smashset::make_block_normal(0, 0, 0.0));
    }
    fix.session.explode_at_for_test(5, 5, fix.loc, audio);
    CHECK(fix.session.score() >= 1000000);
    fix.step(idle);
    CHECK(fix.session.active_key_item_pickup_count() == 1);
    for (int t = 0; t < 230 && fix.session.active_key_item_pickup_count() > 0; ++t) {
        fix.freeze_ball();
        fix.step(idle);
    }
    CHECK(fix.key_items.hidden_recover3_found[2] == 1U);

    // Goki all-clear drop (Recover3, hidden slot 1) on GARDEN stage 31.
    for (int attempt = 0; attempt < 30; ++attempt) {
        fix.session.jump_to_stage_for_test(
            31, fix.gp_assets, fix.styles, fix.patterns, fix.key_items, fix.loc);
        if (fix.session.stage_info().stage_had_goki) {
            break;
        }
    }
    REQUIRE(fix.session.stage_info().stage_had_goki);
    for (std::int32_t c = 1; c < smashset::kFieldCols - 1; ++c) {
        for (std::int32_t r = 1; r < smashset::kFieldRows - 1; ++r) {
            auto& st = fix.session.mutable_tile(c, r).stack;
            for (auto& blk : st) {
                if (blk.kind == smashset::BlockKind::Goki) {
                    st.clear();
                    break;
                }
            }
        }
    }
    fix.freeze_ball();
    fix.step(idle);
    CHECK(fix.session.active_key_item_pickup_count() == 1);
    CHECK(fix.session.items().back().item_id == 15 + 2);
    CHECK(fix.session.items().back().hidden_flag_slot == 1);

    // TIME OVER -1800 ItemMiss drop.
    fix.session.jump_to_stage_for_test(
        1, fix.gp_assets, fix.styles, fix.patterns, fix.key_items, fix.loc);
    for (std::int32_t c = 1; c < smashset::kFieldCols - 1; ++c) {
        for (std::int32_t r = 1; r < smashset::kFieldRows - 1; ++r) {
            fix.session.mutable_tile(c, r).stack.clear();
        }
    }
    fix.session.mutable_tile(18, 9).stack.push_back(smashset::make_block_marble(3, 0.0));
    bool spawned_item_miss = false;
    for (int t = 0; t < smashset::kNormalStageTimeLimitFrames + 1805; ++t) {
        fix.freeze_ball();
        fix.session.mutable_paddle().life = 9;
        fix.step(idle);
        for (const auto& it : fix.session.items()) {
            if (it.item_id == 15 + 22) {
                spawned_item_miss = true;
            }
        }
        if (spawned_item_miss) {
            break;
        }
    }
    CHECK(spawned_item_miss);
}
