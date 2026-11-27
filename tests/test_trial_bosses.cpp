#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

#include "core/audio_events.hpp"
#include "core/bmp_loader.hpp"
#include "core/engine.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "core/key_item_set.hpp"
#include "core/ranking.hpp"
#include "core/stage_patterns.hpp"
#include "game/menu_assets.hpp"
#include "game/scenes.hpp"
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
    assets.title_logo = make_solid_bmp(400, 80, smashset::Color32{220, 240, 255, 255});
    assets.panel1 = make_solid_bmp(472, 170, smashset::Color32{20, 20, 40, 255});
    assets.panel2 = make_solid_bmp(304, 140, smashset::Color32{30, 30, 60, 255});
    assets.panel3 = make_solid_bmp(472, 170, smashset::Color32{15, 25, 35, 255});
    assets.window_bg = make_solid_bmp(640, 32, smashset::Color32{0, 166, 219, 255});
    assets.window_h = make_solid_bmp(640, 6, smashset::Color32{254, 254, 254, 255});
    assets.window_v = make_solid_bmp(6, 480, smashset::Color32{254, 254, 254, 255});
    assets.win_corner = make_solid_bmp(12, 12, smashset::Color32{254, 254, 254, 255});
    assets.bg_default = make_solid_bmp(16, 16, smashset::Color32{16, 24, 40, 255});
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

[[nodiscard]] smashset::GameplayAssets make_synthetic_gameplay_assets() {
    smashset::GameplayAssets assets;
    assets.loaded = true;
    assets.ball = make_solid_bmp(18, 72, smashset::Color32{255, 255, 255, 255});
    assets.big_ball = make_solid_bmp(27, 108, smashset::Color32{255, 255, 100, 255});
    assets.bullet = make_solid_bmp(16, 16, smashset::Color32{255, 255, 80, 255});
    return assets;
}

[[nodiscard]] bool has_audio_cmd(const std::vector<smashset::AudioCommand>& cmds,
                                 const smashset::AudioCommand& expected) {
    return std::find(cmds.begin(), cmds.end(), expected) != cmds.end();
}

void tap_engine_key(smashset::Engine& eng,
                    std::uint8_t dik_code,
                    std::vector<smashset::AudioCommand>* audio = nullptr) {
    smashset::InputState down;
    down.keys[dik_code] = true;
    eng.tick(down);
    if (audio != nullptr) {
        auto c = eng.take_audio_commands();
        audio->insert(audio->end(), c.begin(), c.end());
    } else {
        (void)eng.take_audio_commands();
    }
    smashset::InputState up;
    eng.tick(up);
    if (audio != nullptr) {
        auto c = eng.take_audio_commands();
        audio->insert(audio->end(), c.begin(), c.end());
    } else {
        (void)eng.take_audio_commands();
    }
}

void park_balls(smashset::TrialSession& session) {
    session.mutable_paddle().serve_timer = 0;
    for (auto& b : session.mutable_balls()) {
        b.x = 200.0;
        b.y = 24.0;
        b.prev_x = b.x;
        b.prev_y = b.y;
        b.vx = 0.0;
        b.vy = 0.0;
        b.endless_timer = 0;
        b.smash_timer = 0;
    }
}

struct BossFixture {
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
    smashset::TrialSession session;
    smashset::KeyStateTracker tracker;

    void jump_to_stage(std::int32_t stage) {
        std::vector<smashset::AudioCommand> init_audio;
        session.init(menu_assets,
                     gp_assets,
                     styles,
                     patterns,
                     ranking,
                     key_items,
                     game_data,
                     loc,
                     false,
                     0xBEEF1234U,
                     active_music,
                     init_audio);
        session.jump_to_stage_for_test(stage, gp_assets, styles, patterns, key_items, loc);
        park_balls(session);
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

    void strike_enemy_with_ball(std::size_t idx,
                                bool smash,
                                std::vector<smashset::AudioCommand>* audio = nullptr) {
        const auto& tgt = session.enemies()[idx];
        auto& b0 = session.mutable_balls()[0];
        b0.smash_timer = smash ? 40 : 0;
        b0.vx = -8.0;
        b0.vy = 0.0;
        b0.x = tgt.x + tgt.vx + (tgt.radius + b0.radius) * 0.5 + 8.0;
        b0.y = std::clamp(tgt.y + tgt.vy, 14.0, 118.0);
        b0.prev_x = b0.x;
        b0.prev_y = b0.y;
        b0.endless_timer = 0;
        smashset::InputState idle;
        step(idle, audio);
        park_balls(session);
    }
};

}  // namespace

TEST_CASE("Stage 10 BigEye1 takes normal/smash/bullet/bomb damage, spawns SmallEyes, drops BallBomb") {
    BossFixture fix;
    fix.jump_to_stage(10);
    REQUIRE(fix.session.enemies().size() == 1U);
    CHECK(fix.session.enemies()[0].kind == smashset::EnemyKind::BigEye1);
    CHECK(fix.session.enemies()[0].hp == 10);

    // 1. Normal ball deals 1 dmg (10 -> 9).
    fix.strike_enemy_with_ball(0U, false);
    CHECK(fix.session.enemies()[0].hp == 9);

    // 2. Smash ball deals 3 dmg (9 -> 6).
    fix.strike_enemy_with_ball(0U, true);
    CHECK(fix.session.enemies()[0].hp == 6);

    // 3. MachineGun bullet deals 1 dmg (6 -> 5).
    fix.session.mutable_paddle().sight.visible = true;
    fix.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining = 120;
    fix.session.mutable_paddle().mg_fire_tick = 2;
    smashset::InputState idle;
    const std::int32_t hp_before_mg = fix.session.enemies()[0].hp;
    for (int t = 0; t < 80 && fix.session.enemies()[0].hp == hp_before_mg; ++t) {
        const auto& tgt = fix.session.enemies()[0];
        const double py = std::clamp(tgt.y, 28.0, 104.0);
        fix.session.mutable_paddle().y = py;
        const double dx = (tgt.x + tgt.vx * 18.0) - (fix.session.paddle().x - 3.0);
        const double dy = (tgt.y + tgt.vy * 18.0) - py;
        double ang = std::atan2(dx, -dy);
        if (ang < 0.0) {
            ang += 2.0 * smashset::kPi;
        }
        fix.session.mutable_paddle().sight.angle =
            std::clamp(ang, smashset::kSightP1MinAngle, smashset::kSightP1MaxAngle);
        fix.step(idle);
        park_balls(fix.session);
    }
    CHECK(fix.session.enemies()[0].hp == hp_before_mg - 1);
    fix.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining = 0;
    fix.session.mutable_paddle().sight.visible = false;
    for (int t = 0; t < 40 && !fix.session.bullets().empty(); ++t) {
        fix.step(idle);
        park_balls(fix.session);
    }
    const std::int32_t hp_after_mg = fix.session.enemies()[0].hp;

    // 4. Bomb blast hits BigEye1 for 1 dmg AND spawns 10 SmallEye minions.
    const double be_x = fix.session.enemies()[0].x;
    const double be_y = fix.session.enemies()[0].y;
    std::vector<smashset::AudioCommand> audio;
    fix.session.explode_at_for_test(
        static_cast<std::int32_t>(be_x) / 12, static_cast<std::int32_t>(be_y) / 12, fix.loc, audio);
    CHECK(fix.session.enemies()[0].hp == hp_after_mg - 1);
    std::int32_t small_eyes = 0;
    for (const auto& e : fix.session.enemies()) {
        if (e.kind == smashset::EnemyKind::SmallEye) {
            ++small_eyes;
        }
    }
    CHECK(small_eyes == 10);

    // 5. Finish remaining HP -> +10,000 score & BallBomb key item drop.
    const std::int32_t score_before_kill = fix.session.score();
    for (int hit = 0; hit < 6 && fix.session.remaining_boss_count() > 0; ++hit) {
        fix.strike_enemy_with_ball(0U, true);
    }
    CHECK(fix.session.remaining_boss_count() == 0);
    CHECK(fix.session.score() >= score_before_kill + 10000);
    bool dropped_ball_bomb = false;
    for (const auto& it : fix.session.items()) {
        if (it.item_id == 15 + 18) {
            dropped_ball_bomb = true;
        }
    }
    CHECK(dropped_ball_bomb);
}

TEST_CASE("Stage 20 Ryman1 resists normal balls, counters MachineGun, takes Smash/Bomb, drops ShortCut") {
    BossFixture fix;
    fix.jump_to_stage(20);
    REQUIRE(fix.session.enemies().size() == 1U);
    CHECK(fix.session.enemies()[0].kind == smashset::EnemyKind::Ryman1);
    const std::int32_t initial_hp = fix.session.enemies()[0].hp;

    // 1. Normal ball deals 0 damage.
    fix.strike_enemy_with_ball(0U, false);
    CHECK(fix.session.enemies()[0].hp == initial_hp);

    // 2. MachineGun triggers negative item counter-attack without reducing HP.
    fix.session.mutable_paddle().sight.visible = true;
    fix.session.mutable_paddle().sight.angle = smashset::kSightP1CenterAngle;
    fix.session.mutable_paddle().y = fix.session.enemies()[0].y;
    fix.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining = 30;
    fix.session.mutable_paddle().mg_fire_tick = 2;
    smashset::InputState idle;
    bool counter_spawned = false;
    for (int t = 0; t < 40; ++t) {
        fix.step(idle);
        park_balls(fix.session);
        for (const auto& it : fix.session.items()) {
            if (it.is_negative_item()) {
                counter_spawned = true;
            }
        }
        if (counter_spawned) {
            break;
        }
    }
    CHECK(counter_spawned);
    CHECK(fix.session.enemies()[0].hp == initial_hp);
    fix.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining = 0;
    fix.session.mutable_paddle().sight.visible = false;

    // 3. Bomb deals 2 damage.
    std::vector<smashset::AudioCommand> audio;
    fix.session.explode_at_for_test(
        static_cast<std::int32_t>(fix.session.enemies()[0].x) / 12,
        static_cast<std::int32_t>(fix.session.enemies()[0].y) / 12,
        fix.loc,
        audio);
    CHECK(fix.session.enemies()[0].hp == initial_hp - 2);

    // 4. Smash balls (-3 each) defeat Ryman1 (+20,000 pts, drops KeyItem_ShortCut = 15 + 20).
    const std::int32_t score_before = fix.session.score();
    for (int hit = 0; hit < 10 && fix.session.remaining_boss_count() > 0; ++hit) {
        fix.strike_enemy_with_ball(0U, true);
    }
    CHECK(fix.session.remaining_boss_count() == 0);
    CHECK(fix.session.score() >= score_before + 20000);
    bool dropped_shortcut = false;
    for (const auto& it : fix.session.items()) {
        if (it.item_id == 15 + 20) {
            dropped_shortcut = true;
        }
    }
    CHECK(dropped_shortcut);
}

TEST_CASE("Stage 30 UFO1 immunity, reflected-item kill, 3x Gray1 healing phases, and KeyItem drops work") {
    BossFixture fix;
    fix.jump_to_stage(30);
    REQUIRE(fix.session.enemies().size() == 1U);
    CHECK(fix.session.enemies()[0].kind == smashset::EnemyKind::UFO1);
    CHECK(fix.session.enemies()[0].hp == 6);

    // 1. Immune to normal ball, Smash ball, Bullet, and Bomb.
    fix.strike_enemy_with_ball(0U, false);
    CHECK(fix.session.enemies()[0].hp == 6);
    fix.strike_enemy_with_ball(0U, true);
    CHECK(fix.session.enemies()[0].hp == 6);

    std::vector<smashset::AudioCommand> audio;
    fix.session.explode_at_for_test(6, 5, fix.loc, audio);
    CHECK(fix.session.enemies()[0].hp == 6);

    fix.session.mutable_paddle().sight.visible = true;
    fix.session.mutable_paddle().sight.angle = smashset::kSightP1CenterAngle;
    fix.session.mutable_paddle().y = fix.session.enemies()[0].y;
    fix.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining = 20;
    fix.session.mutable_paddle().mg_fire_tick = 2;
    smashset::InputState idle;
    for (int t = 0; t < 40; ++t) {
        fix.step(idle);
        park_balls(fix.session);
    }
    CHECK(fix.session.enemies()[0].hp == 6);
    fix.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining = 0;
    fix.session.mutable_paddle().sight.visible = false;

    // 2. Reflect 6 negative items left from paddle along y = 66 to defeat UFO1 (+30,000 & 3x Gray1).
    const std::int32_t score_before_ufo = fix.session.score();
    for (int volley = 0; volley < 6; ++volley) {
        fix.session.mutable_paddle().y = 66.0;
        fix.session.mutable_paddle().sight.visible = true;
        fix.session.mutable_paddle().sight.angle = smashset::kSightP1CenterAngle;
        fix.session.spawn_falling_item_for_test(10, 235.0, 66.0, 0, 1);
        for (int t = 0; t < 35; ++t) {
            fix.step(idle);
            park_balls(fix.session);
            if (fix.session.enemies().size() == 3U &&
                fix.session.enemies()[0].kind == smashset::EnemyKind::Gray1) {
                break;
            }
        }
    }
    REQUIRE(fix.session.enemies().size() == 3U);
    CHECK(fix.session.score() >= score_before_ufo + 30000);
    for (const auto& e : fix.session.enemies()) {
        CHECK(e.kind == smashset::EnemyKind::Gray1);
        CHECK(e.hp == 4);
    }

    // 3. Defeat 1st Gray1 -> remaining 2 Gray1s heal +3 HP (4 -> 7) and period 320 -> 200.
    for (int h = 0; h < 10 && fix.session.enemies().size() == 3U; ++h) {
        fix.strike_enemy_with_ball(0U, true);
    }
    REQUIRE(fix.session.enemies().size() == 2U);
    fix.step(idle);
    park_balls(fix.session);
    CHECK(fix.session.enemies()[0].hp == 7);
    CHECK(fix.session.enemies()[0].period == 200);
    CHECK(fix.session.enemies()[1].hp == 7);

    // 4. Defeat 2nd Gray1 -> final Gray1 heals +3 HP and period 200 -> 100.
    for (int h = 0; h < 12 && fix.session.enemies().size() == 2U; ++h) {
        fix.strike_enemy_with_ball(0U, true);
    }
    REQUIRE(fix.session.enemies().size() == 1U);
    fix.step(idle);
    park_balls(fix.session);
    CHECK(fix.session.enemies()[0].hp == 10);
    CHECK(fix.session.enemies()[0].period == 100);

    // 5. Defeat final Gray1 with 0 equipped KeyItems -> drops KeyItem_UFO (15+26) and bonus Barrier (15+0, slot 1).
    for (int h = 0; h < 15 && fix.session.remaining_boss_count() > 0; ++h) {
        fix.strike_enemy_with_ball(0U, true);
    }
    CHECK(fix.session.remaining_boss_count() == 0);
    bool got_ufo_drop = false;
    bool got_bonus_barrier = false;
    for (const auto& it : fix.session.items()) {
        if (it.item_id == 15 + 26) {
            got_ufo_drop = true;
        }
        if (it.item_id == 15 + 0 && it.hidden_flag_slot == 1) {
            got_bonus_barrier = true;
        }
    }
    CHECK(got_ufo_drop);
    CHECK(got_bonus_barrier);
}

TEST_CASE("Full TRIAL Stage 30 clear persists Ranking.sav + KeyItemSet.sav and unlocks SPEED; debug mode suppresses saves") {
    auto run_clear_flow = [](bool debug_mode, const std::filesystem::path& save_root) {
        smashset::Engine eng;
        eng.init_synthetic(make_synthetic_menu_assets(),
                           smashset::default_game_data(),
                           smashset::default_ranking_data(),
                           smashset::default_key_config(),
                           0x55551111U,
                           smashset::Localization{},
                           smashset::default_key_item_set(),
                           save_root);
        eng.set_gameplay_assets(make_synthetic_gameplay_assets());
        if (debug_mode) {
            eng.enable_debug_mode(false);
        }
        (void)eng.take_audio_commands();

        smashset::InputState idle;
        for (int t = 0; t < 10; ++t) {
            eng.tick(idle);
        }
        tap_engine_key(eng, smashset::dik::kReturn);  // Title -> PlayModeSelect
        for (int t = 0; t < 10; ++t) {
            eng.tick(idle);
        }
        tap_engine_key(eng, smashset::dik::kReturn);  // PlayModeSelect -> TRIAL
        REQUIRE(eng.current_scene() == smashset::SceneId::Trial);

        auto& ts = eng.mutable_trial_session();
        ts.jump_to_stage_for_test(
            30, eng.gameplay_assets(), eng.stage_styles(), eng.stage_patterns(), eng.key_item_set(), eng.localization());

        auto step_eng_park = [&]() {
            ts.mutable_paddle().serve_timer = 0;
            for (auto& b : ts.mutable_balls()) {
                b.x = 200.0;
                b.y = 24.0;
                b.prev_x = b.x;
                b.prev_y = b.y;
                b.vx = 0.0;
                b.vy = 0.0;
                b.endless_timer = 0;
                b.smash_timer = 0;
            }
            eng.tick(idle);
            (void)eng.take_audio_commands();
        };

        // Defeat UFO1 via 6 reflected items.
        for (int volley = 0; volley < 6; ++volley) {
            ts.mutable_paddle().y = 66.0;
            ts.mutable_paddle().sight.visible = true;
            ts.mutable_paddle().sight.angle = smashset::kSightP1CenterAngle;
            ts.spawn_falling_item_for_test(10, 235.0, 66.0, 0, 1);
            for (int t = 0; t < 35 && ts.enemies().size() == 1U; ++t) {
                step_eng_park();
            }
        }
        REQUIRE(ts.enemies().size() == 3U);

        // Defeat all 3 Gray1 entities using smash balls.
        for (int guard = 0; guard < 30 && ts.remaining_boss_count() > 0; ++guard) {
            const auto& tgt = ts.enemies().front();
            auto& b0 = ts.mutable_balls()[0];
            b0.smash_timer = 40;
            b0.vx = -8.0;
            b0.vy = 0.0;
            b0.x = tgt.x + (tgt.radius + b0.radius) * 0.5 + 8.0;
            b0.y = tgt.y;
            b0.prev_x = b0.x;
            b0.prev_y = b0.y;
            b0.endless_timer = 0;
            ts.mutable_paddle().serve_timer = 0;
            eng.tick(idle);
            (void)eng.take_audio_commands();
        }
        REQUIRE(ts.remaining_boss_count() == 0);

        // Catch dropped KeyItem_UFO (and bonus Barrier in non-debug run where slots start empty).
        for (int t = 0; t < 300 && ts.phase() == smashset::TrialPhase::Playing; ++t) {
            double best_x = -100.0;
            double target_y = ts.paddle().y;
            for (const auto& it : ts.items()) {
                if (it.alive && it.is_key_item() && it.x > best_x) {
                    best_x = it.x;
                    target_y = it.y;
                }
            }
            ts.mutable_paddle().y = std::clamp(
                target_y, 12.0 + ts.paddle().half_length(), 120.0 - ts.paddle().half_length());
            step_eng_park();
        }
        CHECK(ts.phase() == smashset::TrialPhase::GameClear);
        CHECK(eng.ranking_data().trial.cleared);

        // Step 1 frame so stage_end_processed_ triggers save requests, then exit via end_menu.
        eng.tick(idle);
        for (int t = 0; t < 10; ++t) {
            eng.tick(idle);
        }
        tap_engine_key(eng, smashset::dik::kDown);    // Select EXIT
        tap_engine_key(eng, smashset::dik::kReturn);  // Return to PlayModeSelect
        CHECK(eng.current_scene() == smashset::SceneId::PlayModeSelect);

        // Verify SPEED mode (index 1) is now unlocked.
        tap_engine_key(eng, smashset::dik::kDown);
        std::vector<smashset::AudioCommand> mode_audio;
        tap_engine_key(eng, smashset::dik::kReturn, &mode_audio);
        CHECK(eng.last_action() == smashset::MenuAction::StartSpeed);
        CHECK(eng.current_scene() == smashset::SceneId::Trial);
        CHECK(eng.trial_session().mode() == smashset::SinglePlayMode::Speed);
        CHECK(has_audio_cmd(mode_audio, smashset::AudioCommand::play_sfx(smashset::SfxId::Cat1)));
    };

    const std::filesystem::path temp_real =
        std::filesystem::temp_directory_path() / "smashset_test_trial_clear_real";
    const std::filesystem::path temp_dbg =
        std::filesystem::temp_directory_path() / "smashset_test_trial_clear_dbg";
    std::error_code ec;
    std::filesystem::remove_all(temp_real, ec);
    std::filesystem::remove_all(temp_dbg, ec);

    run_clear_flow(false, temp_real);
    const std::filesystem::path real_ranking = temp_real / "Save" / "Ranking.sav";
    const std::filesystem::path real_keys = temp_real / "Save" / "KeyItemSet.sav";
    REQUIRE(std::filesystem::exists(real_ranking));
    REQUIRE(std::filesystem::exists(real_keys));
    CHECK(std::filesystem::file_size(real_ranking) == smashset::kRankingByteSize);
    const auto reloaded_rank = smashset::load_ranking_data_from_file(real_ranking);
    REQUIRE(reloaded_rank.ok());
    CHECK(reloaded_rank.value().trial.cleared);
    const auto reloaded_keys = smashset::load_key_item_set_from_file(real_keys);
    REQUIRE(reloaded_keys.ok());
    CHECK(reloaded_keys.value().owned_counts[26] >= 1);  // KeyItem_UFO
    CHECK(reloaded_keys.value().hidden_barrier_found[1] == 1U);

    run_clear_flow(true, temp_dbg);
    CHECK(!std::filesystem::exists(temp_dbg / "Save" / "Ranking.sav"));
    CHECK(!std::filesystem::exists(temp_dbg / "Save" / "KeyItemSet.sav"));

    std::filesystem::remove_all(temp_real, ec);
    std::filesystem::remove_all(temp_dbg, ec);
}
