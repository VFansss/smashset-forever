#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "core/key_item_set.hpp"
#include "core/stage_patterns.hpp"
#include "game/trial/stage_generator.hpp"
#include "game/trial/trial_types.hpp"
#include "test_harness.hpp"

namespace {

[[nodiscard]] std::int32_t count_block_kind(
    const std::array<std::array<smashset::FieldTile, smashset::kFieldRows>, smashset::kFieldCols>& grid,
    smashset::BlockKind kind) noexcept {
    std::int32_t count = 0;
    for (std::int32_t c = 0; c < smashset::kFieldCols; ++c) {
        for (std::int32_t r = 0; r < smashset::kFieldRows; ++r) {
            for (const smashset::Block& b :
                 grid[static_cast<std::size_t>(c)][static_cast<std::size_t>(r)].stack) {
                if (b.alive && b.kind == kind) {
                    ++count;
                }
            }
        }
    }
    return count;
}

}  // namespace

TEST_CASE("try_add_block_to_tile enforces no_stack_above invariants") {
    smashset::FieldTile tile;
    smashset::Block normal_low = smashset::make_block_normal(0, 0, 0.0);
    smashset::Block blocking = smashset::make_block_normal(20, 0, 0.0);  // no_stack_above = true
    smashset::Block extra = smashset::make_block_normal(1, 0, 0.0);

    CHECK(smashset::try_add_block_to_tile(tile, normal_low));
    CHECK(smashset::try_add_block_to_tile(tile, blocking));
    CHECK(!smashset::try_add_block_to_tile(tile, extra));
    CHECK(tile.stack.size() == 2U);
}

TEST_CASE("generate_trial_stage builds perimeter walls, life tiles, bombs, and Marble HP") {
    const auto styles = smashset::default_stage_styles();
    const auto patterns = smashset::default_stage_patterns();
    smashset::KeyItemSet keys = smashset::default_key_item_set();
    keys.equipped_slots[0] = 19;  // Present
    keys.owned_counts[19] = 1;

    std::array<std::array<smashset::FieldTile, smashset::kFieldRows>, smashset::kFieldCols> grid{};
    std::vector<smashset::EnemyEntity> enemies;
    smashset::TrialRng rng(0x13572468U);

    // Stage 1: style_index == (1/5) % 8 == 0 ("NORMAL").
    const auto info1 =
        smashset::generate_trial_stage(1, styles, patterns, keys, rng, grid, enemies);
    CHECK(!info1.is_boss_stage);
    CHECK(!info1.is_bonus_stage);
    CHECK(info1.style_index == 0);
    CHECK(enemies.empty());

    // Perimeter: top/bottom col 1..19 walls, col 0 P2 sliders, col 20 P1 sliders + life tiles rows 1..9.
    CHECK(grid[0][0].stack.empty());
    REQUIRE(!grid[1][0].stack.empty());
    CHECK(grid[1][0].stack.front().kind == smashset::BlockKind::Wall);
    REQUIRE(!grid[0][5].stack.empty());
    CHECK(grid[0][5].stack.front().kind == smashset::BlockKind::Slider);
    CHECK(grid[0][5].stack.front().slider_player == 1);
    REQUIRE(!grid[20][5].stack.empty());
    CHECK(grid[20][5].stack.front().kind == smashset::BlockKind::Slider);
    CHECK(grid[20][5].stack.front().slider_player == 0);
    for (std::int32_t r = 1; r <= 9; ++r) {
        CHECK(grid[20][static_cast<std::size_t>(r)].floor.is_life_tile);
        CHECK(grid[20][static_cast<std::size_t>(r)].floor.life_player == 0);
    }

    const std::int32_t bombs = count_block_kind(grid, smashset::BlockKind::Bomb);
    CHECK(bombs >= 5);
    CHECK(bombs <= 8);
    CHECK(count_block_kind(grid, smashset::BlockKind::Marble) == 1);

    // Verify Marble HP equals min(1 + nearby 5x5 bomb count, 4).
    for (std::int32_t c = 0; c < smashset::kFieldCols; ++c) {
        for (std::int32_t r = 0; r < smashset::kFieldRows; ++r) {
            for (const auto& b :
                 grid[static_cast<std::size_t>(c)][static_cast<std::size_t>(r)].stack) {
                if (b.kind == smashset::BlockKind::Marble) {
                    std::int32_t near_bombs = 0;
                    for (std::int32_t dc = -2; dc <= 2; ++dc) {
                        for (std::int32_t dr = -2; dr <= 2; ++dr) {
                            const std::int32_t nc = c + dc;
                            const std::int32_t nr = r + dr;
                            if (nc >= 0 && nc < smashset::kFieldCols && nr >= 0 &&
                                nr < smashset::kFieldRows) {
                                for (const auto& nb :
                                     grid[static_cast<std::size_t>(nc)]
                                         [static_cast<std::size_t>(nr)].stack) {
                                    if (nb.kind == smashset::BlockKind::Bomb) {
                                        ++near_bombs;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    CHECK(b.max_hp == std::min<std::int32_t>(1 + near_bombs, 4));
                }
            }
        }
    }

    // Check style rotation across stages, OFFICE/CITY WallRyman, GARDEN/SHED Goki, and Present PlusItem.
    bool saw_plus_item = false;
    bool saw_goki = false;
    bool saw_wall_ryman = false;
    for (std::uint32_t s_seed = 1U; s_seed <= 40U; ++s_seed) {
        smashset::TrialRng rgen(s_seed * 977U + 3U);
        const std::int32_t st_office = 16;  // 16 / 5 == 3 ("OFFICE")
        const auto office_info =
            smashset::generate_trial_stage(st_office, styles, patterns, keys, rgen, grid, enemies);
        CHECK(office_info.style_index == 3);
        if (count_block_kind(grid, smashset::BlockKind::WallRyman) > 0) {
            saw_wall_ryman = true;
        }
        if (count_block_kind(grid, smashset::BlockKind::PlusItem) > 0) {
            saw_plus_item = true;
        }

        const std::int32_t st_garden = 31;  // 31 / 5 == 6 ("GARDEN")
        const auto garden_info =
            smashset::generate_trial_stage(st_garden, styles, patterns, keys, rgen, grid, enemies);
        CHECK(garden_info.style_index == 6);
        if (garden_info.stage_had_goki && count_block_kind(grid, smashset::BlockKind::Goki) > 0) {
            saw_goki = true;
        }
    }
    CHECK(saw_wall_ryman);
    CHECK(saw_plus_item);
    CHECK(saw_goki);
}

TEST_CASE("generate_trial_stage handles bonus stages with and without BallBomb and Trial boss order") {
    const auto styles = smashset::default_stage_styles();
    const auto patterns = smashset::default_stage_patterns();
    smashset::KeyItemSet no_bb = smashset::default_key_item_set();
    smashset::KeyItemSet with_bb = smashset::default_key_item_set();
    with_bb.owned_counts[18] = 5;
    with_bb.equipped_slots[0] = 18;

    std::array<std::array<smashset::FieldTile, smashset::kFieldRows>, smashset::kFieldCols> grid{};
    std::vector<smashset::EnemyEntity> enemies;

    std::array<bool, 6> seen_no_bb{};
    std::array<bool, 6> seen_with_bb{};
    for (std::uint32_t seed = 1U; seed <= 80U; ++seed) {
        smashset::TrialRng r1(seed * 313U);
        const auto o1 = smashset::generate_trial_stage(5, styles, patterns, no_bb, r1, grid, enemies);
        CHECK(o1.is_bonus_stage);
        CHECK(!o1.is_boss_stage);
        REQUIRE(o1.bonus_case >= 0);
        REQUIRE(o1.bonus_case < 4);
        seen_no_bb[static_cast<std::size_t>(o1.bonus_case)] = true;

        smashset::TrialRng r2(seed * 313U);
        const auto o2 = smashset::generate_trial_stage(5, styles, patterns, with_bb, r2, grid, enemies);
        CHECK(o2.is_bonus_stage);
        REQUIRE(o2.bonus_case >= 0);
        REQUIRE(o2.bonus_case < 6);
        seen_with_bb[static_cast<std::size_t>(o2.bonus_case)] = true;
    }
    CHECK(seen_no_bb[0]);
    CHECK(seen_no_bb[3]);
    CHECK(!seen_no_bb[4]);
    CHECK(!seen_no_bb[5]);
    CHECK(seen_with_bb[4]);
    CHECK(seen_with_bb[5]);

    constexpr std::array<smashset::EnemyKind, 7> kExpectedBossKinds{{
        smashset::EnemyKind::BigEye1,
        smashset::EnemyKind::Ryman1,
        smashset::EnemyKind::UFO1,
        smashset::EnemyKind::BigEye2,
        smashset::EnemyKind::Ryman2,
        smashset::EnemyKind::UFO2,
        smashset::EnemyKind::Ryman2,
    }};
    for (std::size_t i = 0; i < kExpectedBossKinds.size(); ++i) {
        const std::int32_t stage = static_cast<std::int32_t>((i + 1U) * 10U);
        smashset::TrialRng rng(0x4242U);
        const auto b_info =
            smashset::generate_trial_stage(stage, styles, patterns, no_bb, rng, grid, enemies);
        CHECK(b_info.is_boss_stage);
        CHECK(!b_info.is_bonus_stage);
        REQUIRE(enemies.size() == 1U);
        CHECK(enemies[0].kind == kExpectedBossKinds[i]);
    }
}

#include "core/game_data.hpp"
#include "game/trial/trial_session.hpp"
#include "translations/localization.hpp"

TEST_CASE("ShortCut KeyItem starts TRIAL session directly at Stage 16") {
    smashset::MenuAssets menu_assets;
    smashset::GameplayAssets gp_assets;
    const auto styles = smashset::default_stage_styles();
    const auto patterns = smashset::default_stage_patterns();
    smashset::KeyItemSet keys = smashset::default_key_item_set();
    keys.owned_counts[20] = 1;
    keys.equipped_slots[0] = 20;  // ShortCut

    smashset::TrialSession session;
    std::optional<smashset::MusicTrack> active_music;
    std::vector<smashset::AudioCommand> audio;
    session.init(menu_assets,
                 gp_assets,
                 styles,
                 patterns,
                 smashset::default_ranking_data(),
                 keys,
                 smashset::default_game_data(),
                 smashset::Localization{},
                 false,
                 0x55AAU,
                 active_music,
                 audio);
    CHECK(session.current_stage() == 16);
    CHECK(session.stage_info().style_index == 3);
}

