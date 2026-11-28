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

[[nodiscard]] smashset::MenuAssets make_menu_assets() {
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

[[nodiscard]] smashset::GameplayAssets make_gp_assets() {
    smashset::GameplayAssets assets;
    assets.loaded = true;
    assets.ball = make_solid_bmp(18, 72, smashset::Color32{220, 230, 255, 255});
    assets.bullet = make_solid_bmp(8, 8, smashset::Color32{255, 255, 80, 255});
    assets.block_default = make_solid_bmp(36, 48, smashset::Color32{120, 160, 220, 255});
    assets.floor_default = make_solid_bmp(36, 48, smashset::Color32{30, 40, 60, 255});
    return assets;
}

struct ModeFixture {
    smashset::MenuAssets menu = make_menu_assets();
    smashset::GameplayAssets gp = make_gp_assets();
    std::vector<smashset::StageStyle> styles = smashset::default_stage_styles();
    smashset::StagePatterns patterns = smashset::default_stage_patterns();
    smashset::RankingData ranking = smashset::default_ranking_data();
    smashset::KeyItemSet key_items = smashset::default_key_item_set();
    smashset::GameData game_data = smashset::default_game_data();
    smashset::KeyConfig key_config = smashset::default_key_config();
    smashset::Localization loc;
    std::optional<smashset::MusicTrack> active_music;
    smashset::TrialSession session;

    void start(smashset::SinglePlayMode mode, std::uint32_t seed = 0x13572468U) {
        std::vector<smashset::AudioCommand> sink;
        session.init(menu,
                     gp,
                     styles,
                     patterns,
                     ranking,
                     key_items,
                     game_data,
                     loc,
                     false,
                     seed,
                     active_music,
                     sink,
                     mode);
    }

    smashset::TrialUpdateResult step(const smashset::InputState& in,
                                     std::vector<smashset::AudioCommand>* audio = nullptr) {
        std::array<bool, smashset::kKeyboardKeyCount> raw = in.keys;
        smashset::KeyStateTracker tracker;
        tracker.update(raw);
        std::vector<smashset::AudioCommand> cmds;
        smashset::TrialUpdateResult res;
        session.tick(tracker,
                     key_config,
                     menu,
                     gp,
                     styles,
                     patterns,
                     game_data,
                     ranking,
                     key_items,
                     loc,
                     false,
                     active_music,
                     cmds,
                     res);
        if (audio != nullptr) {
            audio->insert(audio->end(), cmds.begin(), cmds.end());
        }
        return res;
    }
};

}  // namespace

TEST_CASE("SPEED mode uses 5.5 initial speed, 10x ball acceleration, 1440f timer, BigEye3, and Eye trophy") {
    ModeFixture fix;
    fix.key_items.owned_counts[20] = 1;
    fix.key_items.equipped_slots[0] = 20;  // ShortCut must be ignored in SPEED!
    fix.start(smashset::SinglePlayMode::Speed);

    CHECK(fix.session.mode() == smashset::SinglePlayMode::Speed);
    CHECK(fix.session.current_stage() == 1);  // Not 16
    CHECK(fix.session.target_stages() == 20);
    CHECK(fix.session.stage_timer() == 1440);
    REQUIRE(!fix.session.balls().empty());
    CHECK(std::abs(fix.session.balls()[0].base_speed - 5.5) < 1e-9);

    // 10 ticks at normal SPEED growth (+0.0003/tick).
    smashset::InputState idle;
    for (int t = 0; t < 10; ++t) {
        fix.step(idle);
    }
    CHECK(std::abs(fix.session.balls()[0].base_speed - (5.5 + 10.0 * 0.0003)) < 1e-9);

    // SlowBall reduces SPEED growth to +0.00018/tick.
    fix.key_items.owned_counts[25] = 1;
    fix.key_items.equipped_slots[1] = 25;
    fix.start(smashset::SinglePlayMode::Speed);
    for (int t = 0; t < 10; ++t) {
        fix.step(idle);
    }
    CHECK(std::abs(fix.session.balls()[0].base_speed - (5.5 + 10.0 * 0.00018)) < 1e-9);

    // Jump to SPEED Stage 20 -> BigEye3 (17 HP), immune to bullets, drops KeyItem_Eye on death.
    fix.session.jump_to_stage_for_test(
        20, fix.gp, fix.styles, fix.patterns, fix.key_items, fix.loc, smashset::SinglePlayMode::Speed);
    CHECK(fix.session.stage_timer() == 10800);
    REQUIRE(fix.session.enemies().size() == 1U);
    CHECK(fix.session.enemies()[0].kind == smashset::EnemyKind::BigEye3);
    CHECK(fix.session.enemies()[0].hp == 17);

    // Bullets do 0 damage to BigEye3! Advance past serve and place a bullet inside BigEye3.
    fix.session.mutable_paddle().serve_timer = 0;
    fix.session.mutable_paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining = 200;
    fix.session.mutable_paddle().sight.visible = true;
    fix.session.mutable_paddle().sight.angle = smashset::kSightP1CenterAngle;
    fix.step(idle);
    // Fire bullet directly by stepping 3 frames while sight ON.
    for (int t = 0; t < 40; ++t) {
        fix.step(idle);
    }
    CHECK(fix.session.enemies()[0].hp == 17);

    // Explode bombs / defeat BigEye3 on Stage 20 -> KeyItem_Eye spawned + Boss2.mid check at tick 280.
    while (fix.session.scene_ticks() <= 279) {
        fix.step(idle);
    }
    CHECK(fix.active_music == smashset::MusicTrack::Boss2);

    std::vector<smashset::AudioCommand> audio;
    for (int b = 0; b < 17; ++b) {
        fix.session.explode_at_for_test(5, 5, fix.loc, audio, fix.key_items);
    }
    fix.session.mutable_paddle().sight.visible = false;
    fix.step(idle, &audio);
    CHECK(fix.session.remaining_boss_count() == 0);
    CHECK(fix.session.score() >= 10000);  // Bomb defeat awards +10,000
    const bool dropped_eye = std::any_of(
        fix.session.items().begin(),
        fix.session.items().end(),
        [](const smashset::FallingItem& it) { return it.item_id == 15 + 27; });
    CHECK(dropped_eye);

    // Clear items to finish Stage 20 -> SPEED GameClear records ranking.speed.cleared = true!
    for (int f = 0; f < 300; ++f) {
        fix.session.mutable_paddle().y = 66.0;
        fix.step(idle);
        if (fix.session.phase() == smashset::TrialPhase::GameClear) {
            break;
        }
    }
    CHECK(fix.session.phase() == smashset::TrialPhase::GameClear);
    CHECK(fix.ranking.speed.cleared);
    CHECK(fix.key_items.owned_counts[27] == 1);
}

TEST_CASE("PANIC mode guarantees MinusItem on Stage 1, spawns Ryman3 with 1 bomb dmg and Ryman trophy") {
    ModeFixture fix;
    fix.ranking.speed.cleared = true;
    fix.start(smashset::SinglePlayMode::Panic);

    CHECK(fix.session.mode() == smashset::SinglePlayMode::Panic);
    CHECK(fix.session.target_stages() == 20);
    CHECK(fix.session.stage_timer() == 1440);
    REQUIRE(!fix.session.balls().empty());
    CHECK(std::abs(fix.session.balls()[0].base_speed - 2.5) < 1e-9);

    std::int32_t minus_count = 0;
    for (std::int32_t c = 1; c < smashset::kFieldCols - 1; ++c) {
        for (std::int32_t r = 1; r < smashset::kFieldRows - 1; ++r) {
            for (const smashset::Block& b : fix.session.tile(c, r).stack) {
                if (b.kind == smashset::BlockKind::MinusItem) {
                    ++minus_count;
                }
            }
        }
    }
    CHECK(minus_count >= 1);

    // Stage 20 spawns Ryman3 (20 HP), takes -1 per Bomb, drops KeyItem_Ryman (28).
    fix.session.jump_to_stage_for_test(
        20, fix.gp, fix.styles, fix.patterns, fix.key_items, fix.loc, smashset::SinglePlayMode::Panic);
    REQUIRE(fix.session.enemies().size() == 1U);
    CHECK(fix.session.enemies()[0].kind == smashset::EnemyKind::Ryman3);
    CHECK(fix.session.enemies()[0].hp == 20);

    std::vector<smashset::AudioCommand> audio;
    fix.session.explode_at_for_test(4, 5, fix.loc, audio, fix.key_items);
    CHECK(fix.session.enemies()[0].hp == 19);  // Ryman3 bomb deals -1 (vs -2 for Ryman1/2)

    for (int b = 0; b < 19; ++b) {
        fix.session.explode_at_for_test(4, 5, fix.loc, audio, fix.key_items);
    }
    fix.session.mutable_paddle().sight.visible = false;
    smashset::InputState idle;
    fix.step(idle);
    const bool dropped_ryman = std::any_of(
        fix.session.items().begin(),
        fix.session.items().end(),
        [](const smashset::FallingItem& it) { return it.item_id == 15 + 28; });
    CHECK(dropped_ryman);

    for (int f = 0; f < 300; ++f) {
        fix.session.mutable_paddle().y = 66.0;
        fix.step(idle);
        if (fix.session.phase() == smashset::TrialPhase::GameClear) {
            break;
        }
    }
    CHECK(fix.session.phase() == smashset::TrialPhase::GameClear);
    CHECK(fix.ranking.panic.cleared);
    CHECK(fix.key_items.owned_counts[28] == 1);
}

TEST_CASE("GUN mode grants MachineGun on serve, spawns BigEye4 and 12x9 Marble_GunBoss with End trophy") {
    ModeFixture fix;
    fix.ranking.panic.cleared = true;
    fix.start(smashset::SinglePlayMode::Gun);

    CHECK(fix.session.mode() == smashset::SinglePlayMode::Gun);
    CHECK(fix.session.target_stages() == 30);
    CHECK(fix.session.stage_timer() == 720);
    CHECK(std::abs(fix.session.balls()[0].base_speed - 1.0) < 1e-9);
    CHECK(fix.session.remaining_marble_count() == 2);

    // Advance serve_timer 180 -> 0: MachineGun automatically activates and then counts down normally.
    smashset::InputState idle;
    for (int t = 0; t < 180; ++t) {
        fix.step(idle);
    }
    CHECK(fix.session.paddle().is_gauge_active(smashset::GaugeKind::MachineGun));
    const std::int32_t mg_start =
        fix.session.paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining;
    fix.step(idle);
    CHECK(fix.session.paddle().gauges[static_cast<std::size_t>(smashset::GaugeKind::MachineGun)].remaining <
          mg_start);

    // Bonus stage 5 with Gun can spawn Bonus Type 6 (42 Marbles) across seeds.
    bool saw_bonus_type6 = false;
    for (std::uint32_t seed = 1U; seed <= 16U; ++seed) {
        smashset::TrialRng rng(seed);
        std::array<std::array<smashset::FieldTile, smashset::kFieldRows>, smashset::kFieldCols> g;
        std::vector<smashset::EnemyEntity> e;
        const auto info = smashset::generate_trial_stage(
            5, fix.styles, fix.patterns, fix.key_items, rng, g, e, smashset::SinglePlayMode::Gun);
        if (info.bonus_case == 6) {
            std::int32_t marbles = 0;
            for (const auto& col : g) {
                for (const auto& tile : col) {
                    for (const auto& b : tile.stack) {
                        if (b.kind == smashset::BlockKind::Marble) {
                            ++marbles;
                        }
                    }
                }
            }
            CHECK(marbles == 42);
            saw_bonus_type6 = true;
            break;
        }
    }
    CHECK(saw_bonus_type6);

    // Stage 10 spawns BigEye4 (27 HP).
    fix.session.jump_to_stage_for_test(
        10, fix.gp, fix.styles, fix.patterns, fix.key_items, fix.loc, smashset::SinglePlayMode::Gun);
    REQUIRE(fix.session.enemies().size() == 1U);
    CHECK(fix.session.enemies()[0].kind == smashset::EnemyKind::BigEye4);
    CHECK(fix.session.enemies()[0].hp == 27);

    // Stage 30 spawns 108 Marble_GunBoss tiles (4 HP each) and 2700f timer.
    fix.session.jump_to_stage_for_test(
        30, fix.gp, fix.styles, fix.patterns, fix.key_items, fix.loc, smashset::SinglePlayMode::Gun);
    CHECK(fix.session.stage_timer() == 2700);
    CHECK(fix.session.remaining_marble_count() == 108);
    CHECK(fix.session.remaining_boss_count() == 0);
    CHECK(fix.session.tile(1, 1).stack.back().is_gun_boss_marble);
    CHECK(fix.session.tile(1, 1).stack.back().hp_index == 3);

    // Clear 107 marbles leaving only (1, 1), then bomb (1, 1) 4 times -> spawns KeyItem_End!
    for (std::int32_t c = 1; c <= 12; ++c) {
        for (std::int32_t r = 1; r <= 9; ++r) {
            if (c == 1 && r == 1) {
                continue;
            }
            fix.session.mutable_tile(c, r).stack.clear();
        }
    }
    CHECK(fix.session.remaining_marble_count() == 1);
    std::vector<smashset::AudioCommand> audio;
    for (int b = 0; b < 4; ++b) {
        fix.session.explode_at_for_test(1, 1, fix.loc, audio, fix.key_items);
    }
    CHECK(fix.session.remaining_marble_count() == 0);
    const bool dropped_end = std::any_of(
        fix.session.items().begin(),
        fix.session.items().end(),
        [](const smashset::FallingItem& it) { return it.item_id == 15 + 29; });
    CHECK(dropped_end);

    fix.session.mutable_paddle().sight.visible = false;
    for (int f = 0; f < 300; ++f) {
        fix.session.mutable_paddle().y = 66.0;
        fix.step(idle);
        if (fix.session.phase() == smashset::TrialPhase::GameClear) {
            break;
        }
    }
    CHECK(fix.session.phase() == smashset::TrialPhase::GameClear);
    CHECK(fix.ranking.gun.cleared);
    CHECK(fix.key_items.owned_counts[29] == 1);

    // Repeating St.30 once KeyItem_End is already owned drops KeyItem_MachineGun (hidden_flag_slot=2).
    fix.session.jump_to_stage_for_test(
        30, fix.gp, fix.styles, fix.patterns, fix.key_items, fix.loc, smashset::SinglePlayMode::Gun);
    for (std::int32_t c = 1; c <= 12; ++c) {
        for (std::int32_t r = 1; r <= 9; ++r) {
            if (c == 1 && r == 1) {
                continue;
            }
            fix.session.mutable_tile(c, r).stack.clear();
        }
    }
    for (int b = 0; b < 4; ++b) {
        fix.session.explode_at_for_test(1, 1, fix.loc, audio, fix.key_items);
    }
    const bool dropped_mg_flag = std::any_of(
        fix.session.items().begin(),
        fix.session.items().end(),
        [](const smashset::FallingItem& it) {
            return it.item_id == 15 + 5 && it.hidden_flag_slot == 2;
        });
    CHECK(dropped_mg_flag);
}
