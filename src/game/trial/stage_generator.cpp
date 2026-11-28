#include "game/trial/stage_generator.hpp"

#include <algorithm>
#include <cmath>

namespace smashset {

namespace {

[[nodiscard]] constexpr bool block_normal_no_stack(std::int32_t id) noexcept {
    switch (id) {
        case 20:
        case 21:
        case 22:
        case 23:
        case 34:
        case 40:
        case 41:
        case 50:
        case 51:
        case 52:
        case 53:
            return true;
        default:
            return false;
    }
}

[[nodiscard]] constexpr std::int32_t block_normal_height(std::int32_t id) noexcept {
    if ((id >= 6 && id <= 8) || (id >= 10 && id <= 15) || id == 30 || id == 31) {
        return 2;
    }
    if (id == 22 || (id >= 32 && id <= 34)) {
        return 3;
    }
    if (id == 21 || id == 35) {
        return 6;
    }
    if (id == 20) {
        return 8;
    }
    return 1;
}

[[nodiscard]] constexpr bool block_hard_no_stack(std::int32_t id) noexcept {
    return !(id >= 2 && id <= 4);
}

[[nodiscard]] constexpr std::int32_t block_hard_hp(std::int32_t id) noexcept {
    if (id == 1) {
        return 2;
    }
    if (id >= 6 && id <= 8) {
        return 4;
    }
    if (id == 9) {
        return 3;
    }
    return 1;
}

[[nodiscard]] constexpr std::int32_t block_hard_height(std::int32_t id) noexcept {
    if (id == 1) {
        return 2;
    }
    if (id >= 2 && id <= 4) {
        return 3;
    }
    if (id >= 6 && id <= 8) {
        return 6;
    }
    if (id == 9) {
        return 9;
    }
    return 1;
}

[[nodiscard]] constexpr std::int32_t wall_height(std::int32_t id) noexcept {
    if (id == 5 || id == 6 || (id >= 9 && id <= 12)) {
        return 2;
    }
    return 1;
}

[[nodiscard]] std::int32_t pick_from_list(const std::vector<std::int32_t>& ids,
                                          std::int32_t roll,
                                          std::int32_t fallback = 0) noexcept {
    if (ids.empty()) {
        return fallback;
    }
    const auto idx = static_cast<std::size_t>(std::abs(roll)) % ids.size();
    return ids[idx];
}

void recalc_marble_hp(std::array<std::array<FieldTile, kFieldRows>, kFieldCols>& grid,
                      std::int32_t m_col,
                      std::int32_t m_row) noexcept {
    std::int32_t bomb_count = 0;
    for (std::int32_t dc = -2; dc <= 2; ++dc) {
        for (std::int32_t dr = -2; dr <= 2; ++dr) {
            const std::int32_t c = m_col + dc;
            const std::int32_t r = m_row + dr;
            if (c < 0 || c >= kFieldCols || r < 0 || r >= kFieldRows) {
                continue;
            }
            for (const Block& b : grid[static_cast<std::size_t>(c)][static_cast<std::size_t>(r)].stack) {
                if (b.kind == BlockKind::Bomb) {
                    ++bomb_count;
                    break;
                }
            }
        }
    }
    const std::int32_t hp = std::min<std::int32_t>(1 + bomb_count, 4);
    for (Block& b : grid[static_cast<std::size_t>(m_col)][static_cast<std::size_t>(m_row)].stack) {
        if (b.kind == BlockKind::Marble) {
            b.max_hp = hp;
            b.hp_index = hp - 1;
        }
    }
}

void place_random_bombs(std::int32_t count,
                        std::array<std::array<FieldTile, kFieldRows>, kFieldCols>& grid,
                        TrialRng& rng) noexcept {
    for (std::int32_t n = 0; n < count; ++n) {
        std::int32_t col = 1;
        std::int32_t row = 1;
        for (std::int32_t tries = 0; tries < 10; ++tries) {
            col = rng.next_int(12) + 1;
            row = rng.next_int(9) + 1;
            const auto& st = grid[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)].stack;
            if (st.empty() || !st.back().no_stack_above) {
                break;
            }
        }
        try_add_block_to_tile(
            grid[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)],
            make_block_bomb(rng, static_cast<double>(col * 400 + 300)));
    }
}

void place_random_single_block(BlockKind kind,
                               std::int32_t count,
                               std::array<std::array<FieldTile, kFieldRows>, kFieldCols>& grid,
                               TrialRng& rng,
                               bool* placed_any = nullptr) noexcept {
    for (std::int32_t n = 0; n < count; ++n) {
        std::int32_t col = 1;
        std::int32_t row = 1;
        for (std::int32_t tries = 0; tries < 10; ++tries) {
            col = rng.next_int(9) + 1;
            row = rng.next_int(9) + 1;
            const auto& st = grid[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)].stack;
            if (st.empty() || !st.back().no_stack_above) {
                break;
            }
        }
        const double z = static_cast<double>(col * 400 + 300);
        Block b;
        switch (kind) {
            case BlockKind::PlusItem: b = make_block_plus_item(z); break;
            case BlockKind::MinusItem: b = make_block_minus_item(z); break;
            case BlockKind::Goki: b = make_block_goki(z); break;
            case BlockKind::Marble: b = make_block_marble(2, z); break;
            default: b = make_block_normal(0, 0, z); break;
        }
        const bool ok =
            try_add_block_to_tile(grid[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)], b);
        if (ok && kind == BlockKind::Marble) {
            recalc_marble_hp(grid, col, row);
        }
        if (ok && placed_any != nullptr) {
            *placed_any = true;
        }
    }
}

}  // namespace

std::vector<StageStyle> default_stage_styles() {
    return std::vector<StageStyle>{
        StageStyle{"NORMAL", {0, 1, 2, 3, 4, 5}, {0, 1}, {1}, {0, 1}, {0}},
        StageStyle{"DICE", {40, 41}, {6, 7}, {1}, {4}, {4}},
        StageStyle{"BLOCK", {50, 51, 52, 53}, {8}, {1}, {2}, {2}},
        StageStyle{"OFFICE", {20, 21, 22, 23}, {2, 3, 4}, {1}, {3}, {3}},
        StageStyle{"SHED", {10, 11}, {0, 1}, {1}, {1, 5}, {1}},
        StageStyle{"CITY", {30, 31, 32, 33, 34, 35}, {6, 7, 8}, {1}, {6}, {5}},
        StageStyle{"GARDEN", {12, 13, 14, 15}, {2, 3}, {1}, {7}, {7}},
        StageStyle{"DUNGEON", {42, 43, 44}, {9}, {1}, {8, 9}, {9}},
    };
}

Block make_block_normal(std::int32_t variant_id,
                        std::int32_t anim_seed,
                        double initial_z) noexcept {
    Block b;
    b.kind = BlockKind::Normal;
    b.variant_id = variant_id;
    b.no_stack_above = block_normal_no_stack(variant_id);
    b.height_units = block_normal_height(variant_id);
    b.z = initial_z;
    if (variant_id == 35) {
        b.frame_count = 12;
        b.anim_delay = 3;
        b.anim_frame = std::abs(anim_seed) % 12;
    } else if (variant_id >= 50 && variant_id <= 53) {
        b.frame_count = 8;
        b.anim_delay = 4;
        b.anim_frame = std::abs(anim_seed) % 8;
    } else if (variant_id == 31) {
        b.frame_count = 3;
        b.anim_delay = 0;
    }
    return b;
}

Block make_block_hard(std::int32_t variant_id, double initial_z) noexcept {
    Block b;
    b.kind = BlockKind::Hard;
    b.variant_id = variant_id;
    b.no_stack_above = block_hard_no_stack(variant_id);
    b.height_units = block_hard_height(variant_id);
    b.max_hp = block_hard_hp(variant_id);
    b.hp_index = b.max_hp - 1;
    b.z = initial_z;
    return b;
}

Block make_block_bomb(TrialRng& rng, double initial_z) noexcept {
    Block b;
    b.kind = BlockKind::Bomb;
    b.variant_id = 1;
    b.height_units = 2;
    b.frame_count = 12;
    b.anim_delay = 3;
    b.bomb_sfx_alt = (rng.next_int(2) != 0);
    b.z = initial_z;
    return b;
}

Block make_block_plus_item(double initial_z) noexcept {
    Block b;
    b.kind = BlockKind::PlusItem;
    b.variant_id = 1;
    b.height_units = 2;
    b.anim_delay = 3;
    b.z = initial_z;
    return b;
}

Block make_block_minus_item(double initial_z) noexcept {
    Block b;
    b.kind = BlockKind::MinusItem;
    b.variant_id = 1;
    b.height_units = 2;
    b.anim_delay = 3;
    b.z = initial_z;
    return b;
}

Block make_block_goki(double initial_z) noexcept {
    Block b;
    b.kind = BlockKind::Goki;
    b.variant_id = 0;
    b.no_stack_above = true;
    b.height_units = 1;
    b.z = initial_z;
    return b;
}

Block make_block_marble(std::int32_t hp_index, double initial_z) noexcept {
    Block b;
    b.kind = BlockKind::Marble;
    b.variant_id = 0;
    b.no_stack_above = true;
    b.height_units = 2;
    b.frame_count = 4;
    b.anim_delay = 5;
    b.max_hp = std::clamp<std::int32_t>(hp_index + 1, 1, 4);
    b.hp_index = std::clamp<std::int32_t>(hp_index, 0, 3);
    b.z = initial_z;
    return b;
}

bool try_add_block_to_tile(FieldTile& tile, Block block) noexcept {
    if (!tile.stack.empty()) {
        const Block& top = tile.stack.back();
        if (top.no_stack_above && block.kind != BlockKind::Bomb && block.kind != BlockKind::Marble) {
            return false;
        }
        block.z = static_cast<double>(static_cast<std::int32_t>(top.top_z()));
    }
    tile.stack.push_back(block);
    return true;
}

EnemyEntity make_enemy(EnemyKind kind, double x, double y, TrialRng& rng) noexcept {
    EnemyEntity e;
    e.kind = kind;
    e.x = x;
    e.y = y;
    e.prev_x = x;
    e.prev_y = y;

    switch (kind) {
        case EnemyKind::BigEye1:
        case EnemyKind::BigEye2:
        case EnemyKind::BigEye3:
        case EnemyKind::BigEye4:
            e.type_id = 6;
            e.team = 3;
            e.mass = 3.0;
            e.target_speed = 0.6;
            e.radius = 25.0 * kInvSqrt5;
            if (kind == EnemyKind::BigEye1) {
                e.hp = 10;
                e.reward_id = 0;
                e.period = 150;
            } else if (kind == EnemyKind::BigEye2) {
                e.hp = 24;
                e.reward_id = 3;
                e.period = 150;
            } else if (kind == EnemyKind::BigEye3) {
                e.hp = 17;
                e.reward_id = 6;
                e.period = 150;
            } else {
                e.hp = 27;
                e.reward_id = 9;
                e.period = 20;
            }
            break;

        case EnemyKind::SmallEye: {
            e.type_id = 5;
            e.team = 3;
            e.mass = 0.3;
            e.target_speed = 1.2;
            e.radius = 12.5 * kInvSqrt5;
            e.hp = 1;
            e.timer = rng.next_int(100);
            const double ang = 2.0 * kPi * static_cast<double>(rng.next_int(1000)) / 1000.0;
            e.vx = polar_vx(ang, 4.0);
            e.vy = polar_vy(ang, 4.0);
            break;
        }

        case EnemyKind::Ryman1:
        case EnemyKind::Ryman2:
        case EnemyKind::Ryman3:
            e.type_id = 7;
            e.team = 3;
            e.mass = 12345.0;
            e.target_speed = 0.0;
            e.radius = 25.0 * kInvSqrt5;
            if (kind == EnemyKind::Ryman1) {
                e.hp = 14;
                e.reward_id = 1;
                e.timer = 80;
                e.period = 160;
            } else if (kind == EnemyKind::Ryman2) {
                e.hp = 20;
                e.reward_id = 4;
                e.timer = 80;
                e.period = 100;
            } else {
                e.hp = 20;
                e.reward_id = 7;
                e.timer = 30;
                e.period = 60;
            }
            break;

        case EnemyKind::Ryman4:
            e.type_id = 4;
            e.team = 3;
            e.mass = 20.0;
            e.target_speed = 0.2;
            e.radius = 14.0 * kInvSqrt5;
            e.hp = 1;
            break;

        case EnemyKind::UFO1:
        case EnemyKind::UFO2:
            e.type_id = 8;
            e.team = 3;
            e.mass = 1234567.0;
            e.target_speed = 0.6;
            e.radius = 58.0 * kInvSqrt5;
            e.hp = (kind == EnemyKind::UFO1) ? 6 : 13;
            e.reward_id = (kind == EnemyKind::UFO1) ? 2 : 5;
            e.period = (kind == EnemyKind::UFO1) ? 260 : 200;
            e.burst_traj = rng.next_int(4) + 2;
            break;

        case EnemyKind::Gray1:
        case EnemyKind::Gray2: {
            e.type_id = 9;
            e.team = 3;
            e.mass = 3.0;
            e.target_speed = 0.5;
            e.radius = 12.0 * kInvSqrt5;
            e.hp = 4;
            e.reward_id = (kind == EnemyKind::Gray1) ? 2 : 5;
            e.period = (kind == EnemyKind::Gray1) ? 320 : 270;
            e.last_boss_count = 3;
            const double ang = 2.0 * kPi * static_cast<double>(rng.next_int(1000)) / 1000.0;
            e.vx = polar_vx(ang, 4.0);
            e.vy = polar_vy(ang, 4.0);
            break;
        }

        case EnemyKind::Goki: {
            e.type_id = 3;
            e.team = 2;
            e.mass = 0.01;
            e.target_speed = 0.6;
            e.radius = 6.0 * kInvSqrt5;
            e.hp = 1;
            const double ang = 2.0 * kPi * static_cast<double>(rng.next_int(1000)) / 1000.0;
            e.vx = polar_vx(ang, 0.6);
            e.vy = polar_vy(ang, 0.6);
            break;
        }
    }

    return e;
}

StageGenerationOutput generate_trial_stage(
    std::int32_t stage,
    const std::vector<StageStyle>& styles,
    const StagePatterns& patterns,
    const KeyItemSet& key_items,
    TrialRng& rng,
    std::array<std::array<FieldTile, kFieldRows>, kFieldCols>& grid,
    std::vector<EnemyEntity>& enemies_out,
    SinglePlayMode mode) {
    StageGenerationOutput info;
    enemies_out.clear();

    const std::vector<StageStyle> fallback_styles = default_stage_styles();
    const std::vector<StageStyle>& active_styles =
        styles.empty() ? fallback_styles : styles;

    const std::size_t style_idx =
        static_cast<std::size_t>(std::max(0, stage) / 5) % active_styles.size();
    const StageStyle& style = active_styles[style_idx];
    info.style_index = static_cast<std::int32_t>(style_idx);

    info.floor_pattern_index = rng.next_int(static_cast<std::int32_t>(kFloorPatternCount));
    const PatternGrid& floor_pat =
        patterns.floors[static_cast<std::size_t>(info.floor_pattern_index)];

    for (std::int32_t col = 0; col < kFieldCols; ++col) {
        for (std::int32_t row = 0; row < kFieldRows; ++row) {
            FieldTile& tile = grid[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)];
            tile.col = col;
            tile.row = row;
            tile.stack.clear();
            tile.local_effects.clear();
            tile.floor = FloorTile{};
            tile.floor.prev_lit = -1;

            if (row >= 1 && row <= 9) {
                if (col == 20) {
                    tile.floor.is_life_tile = true;
                    tile.floor.life_player = 0;
                    Block slider;
                    slider.kind = BlockKind::Slider;
                    slider.slider_player = 0;
                    slider.height_units = 1;
                    slider.frame_count = 6;
                    slider.anim_delay = 5;
                    tile.stack.push_back(slider);
                } else if (col == 0) {
                    tile.floor.is_life_tile = true;
                    tile.floor.life_player = 1;
                    Block slider;
                    slider.kind = BlockKind::Slider;
                    slider.slider_player = 1;
                    slider.height_units = 1;
                    slider.frame_count = 6;
                    slider.anim_delay = 5;
                    tile.stack.push_back(slider);
                } else {
                    const std::int32_t slot =
                        floor_pat[static_cast<std::size_t>(row - 1)][static_cast<std::size_t>(col - 1)];
                    tile.floor.variant_id = pick_from_list(style.fl_normal, slot, 0);
                }
            }
        }
    }

    // Perimeter walls on row = 0 and row = 10 (cols 1..19), matching 0x004157dc.
    const std::int32_t base_wall_id = pick_from_list(style.wall, 0, 0);
    const bool allow_ryman_wall =
        (mode == SinglePlayMode::Gun) || (style.name == "OFFICE" || style.name == "CITY");
    for (std::int32_t col = 1; col < kFieldCols - 1; ++col) {
        {
            Block top_wall;
            top_wall.kind = BlockKind::Wall;
            top_wall.variant_id = base_wall_id + 1;
            top_wall.height_units = wall_height(top_wall.variant_id);
            grid[static_cast<std::size_t>(col)][0U].stack.push_back(top_wall);
        }
        {
            Block bot_wall;
            bot_wall.kind = (allow_ryman_wall && rng.next_int(3) == 0) ? BlockKind::WallRyman
                                                                       : BlockKind::Wall;
            bot_wall.variant_id = base_wall_id;
            bot_wall.height_units = wall_height(bot_wall.variant_id);
            grid[static_cast<std::size_t>(col)][10U].stack.push_back(bot_wall);
        }
    }

    // Boss stages (every 10 stages, 0x00417928).
    if (stage > 0 && stage % 10 == 0) {
        info.is_boss_stage = true;
        std::int32_t boss_id = 0;
        const std::size_t slot = static_cast<std::size_t>((stage / 10) - 1);
        switch (mode) {
            case SinglePlayMode::Speed: {
                constexpr std::array<std::int32_t, 2> kSpeedBossOrder{0, 6};
                boss_id = kSpeedBossOrder[std::min(slot, kSpeedBossOrder.size() - 1U)];
                break;
            }
            case SinglePlayMode::Panic: {
                constexpr std::array<std::int32_t, 2> kPanicBossOrder{1, 7};
                boss_id = kPanicBossOrder[std::min(slot, kPanicBossOrder.size() - 1U)];
                break;
            }
            case SinglePlayMode::Gun: {
                constexpr std::array<std::int32_t, 3> kGunBossOrder{8, 8, 9};
                boss_id = kGunBossOrder[std::min(slot, kGunBossOrder.size() - 1U)];
                break;
            }
            case SinglePlayMode::Trial:
            default: {
                constexpr std::array<std::int32_t, 7> kTrialBossOrder{0, 1, 2, 3, 4, 5, 4};
                boss_id = kTrialBossOrder[std::min(slot, kTrialBossOrder.size() - 1U)];
                break;
            }
        }
        info.boss_id = boss_id;

        info.stage_logs.push_back(TextKey::LogBossDivider);
        info.stage_logs.push_back(TextKey::LogBossStage);
        info.stage_logs.push_back(TextKey::LogBossDivider);

        switch (boss_id) {
            case 0:
                enemies_out.push_back(make_enemy(EnemyKind::BigEye1, 66.0, 66.0, rng));
                if (mode == SinglePlayMode::Trial) {
                    info.stage_logs.push_back(TextKey::LogHintNoBomb);
                }
                break;
            case 1:
                enemies_out.push_back(make_enemy(EnemyKind::Ryman1, 54.0, 66.0, rng));
                if (mode == SinglePlayMode::Trial) {
                    info.stage_logs.push_back(TextKey::LogHintNoMachineGun);
                }
                break;
            case 2:
                enemies_out.push_back(make_enemy(EnemyKind::UFO1, 72.0, 66.0, rng));
                if (mode == SinglePlayMode::Trial) {
                    info.stage_logs.push_back(TextKey::LogHintReflectMinus);
                }
                break;
            case 3:
                enemies_out.push_back(make_enemy(EnemyKind::BigEye2, 66.0, 66.0, rng));
                break;
            case 4:
                enemies_out.push_back(make_enemy(EnemyKind::Ryman2, 54.0, 66.0, rng));
                break;
            case 5:
                enemies_out.push_back(make_enemy(EnemyKind::UFO2, 72.0, 66.0, rng));
                break;
            case 6:
                enemies_out.push_back(make_enemy(EnemyKind::BigEye3, 66.0, 66.0, rng));
                break;
            case 7:
                enemies_out.push_back(make_enemy(EnemyKind::Ryman3, 54.0, 66.0, rng));
                break;
            case 8:
                enemies_out.push_back(make_enemy(EnemyKind::BigEye4, 66.0, 66.0, rng));
                break;
            case 9:
            default:
                for (std::int32_t c = 1; c <= 12; ++c) {
                    for (std::int32_t r = 1; r <= 9; ++r) {
                        Block mb = make_block_marble(3, static_cast<double>((c - 1) * 400 + 300));
                        mb.is_gun_boss_marble = true;
                        try_add_block_to_tile(
                            grid[static_cast<std::size_t>(c)][static_cast<std::size_t>(r)], mb);
                    }
                }
                break;
        }
        return info;
    }

    // Bonus stages (stage % 10 == 5, 0x00416227).
    if (stage > 0 && stage % 10 == 5) {
        info.is_bonus_stage = true;
        const bool ball_bomb_equipped = key_items.is_equipped(18U);
        std::int32_t bonus_case = 0;
        if (mode == SinglePlayMode::Gun) {
            bonus_case = (rng.next_int(2) == 0) ? 6 : rng.next_int(6);
        } else {
            bonus_case = rng.next_int(ball_bomb_equipped ? 6 : 4);
        }
        info.bonus_case = bonus_case;

        switch (bonus_case) {
            case 0: {
                constexpr std::array<std::pair<double, double>, 7> kRymanPos{{
                    {50.0, 42.0},
                    {50.0, 90.0},
                    {70.0, 30.0},
                    {70.0, 66.0},
                    {70.0, 102.0},
                    {90.0, 42.0},
                    {90.0, 90.0},
                }};
                for (const auto& [rx, ry] : kRymanPos) {
                    enemies_out.push_back(make_enemy(EnemyKind::Ryman4, rx, ry, rng));
                }
                place_random_single_block(BlockKind::Marble, 2, grid, rng);
                break;
            }
            case 1:
                for (std::int32_t c = 0; c < 13; ++c) {
                    for (std::int32_t r = 0; r < 9; ++r) {
                        try_add_block_to_tile(
                            grid[static_cast<std::size_t>(c + 1)][static_cast<std::size_t>(r + 1)],
                            make_block_normal(35, c * 9 + r, static_cast<double>(c * 400 + 300)));
                    }
                }
                place_random_single_block(BlockKind::Marble, 2, grid, rng);
                break;
            case 2:
                for (std::int32_t c = 0; c < 13; ++c) {
                    for (std::int32_t r = 0; r < 9; ++r) {
                        const std::int32_t vid = rng.next_int(4) + 50;
                        try_add_block_to_tile(
                            grid[static_cast<std::size_t>(c + 1)][static_cast<std::size_t>(r + 1)],
                            make_block_normal(vid, c * 9 + r, static_cast<double>(c * 400 + 300)));
                    }
                }
                place_random_single_block(BlockKind::Marble, 2, grid, rng);
                break;
            case 3:
                for (std::int32_t c = 0; c < 6; ++c) {
                    for (std::int32_t r = 0; r < 9; ++r) {
                        try_add_block_to_tile(
                            grid[static_cast<std::size_t>(c + 1)][static_cast<std::size_t>(r + 1)],
                            make_block_minus_item(static_cast<double>(c * 400 + 300)));
                    }
                }
                place_random_single_block(BlockKind::Marble, 4, grid, rng);
                break;
            case 4: {
                const StageStyle& office_style =
                    (active_styles.size() > 3U) ? active_styles[3U] : style;
                for (std::int32_t c = 0; c < 7; ++c) {
                    for (std::int32_t r = 0; r < 7; ++r) {
                        if (((c + r) & 3) == 0) {
                            const std::int32_t hard_id =
                                pick_from_list(office_style.bk_hard, rng.next_int(100), 2);
                            try_add_block_to_tile(
                                grid[static_cast<std::size_t>(c + 2)][static_cast<std::size_t>(r + 2)],
                                make_block_hard(hard_id, static_cast<double>((c + 1) * 400 + 300)));
                        }
                    }
                }
                place_random_single_block(BlockKind::Marble, 1, grid, rng);
                break;
            }
            case 5: {
                const StageStyle& dice_style =
                    (active_styles.size() > 1U) ? active_styles[1U] : style;
                for (std::int32_t r = 1; r <= 9; ++r) {
                    for (std::int32_t h = 0; h < 12; ++h) {
                        if ((h % 2) == 0) {
                            const std::int32_t nid =
                                pick_from_list(dice_style.bk_normal, rng.next_int(100), 40);
                            try_add_block_to_tile(
                                grid[11U][static_cast<std::size_t>(r)],
                                make_block_normal(nid, r * 12 + h, 4300.0));
                        } else {
                            const std::int32_t hid =
                                pick_from_list(dice_style.bk_hard, rng.next_int(100), 6);
                            try_add_block_to_tile(
                                grid[11U][static_cast<std::size_t>(r)],
                                make_block_hard(hid, 4300.0));
                        }
                    }
                }
                const std::int32_t m_row = rng.next_int(9) + 1;
                try_add_block_to_tile(
                    grid[11U][static_cast<std::size_t>(m_row)], make_block_marble(0, 4300.0));
                break;
            }
            case 6:
            default:
                for (std::int32_t c = 2; c <= 7; ++c) {
                    for (std::int32_t r = 2; r <= 8; ++r) {
                        const std::int32_t hp_idx = rng.next_int(2);
                        try_add_block_to_tile(
                            grid[static_cast<std::size_t>(c)][static_cast<std::size_t>(r)],
                            make_block_marble(hp_idx, static_cast<double>((c - 1) * 400 + 300)));
                    }
                }
                break;
        }
        return info;
    }

    // Normal stages (0x0041729d).
    std::int32_t block_pat_idx = 0;
    if (stage >= 3) {
        block_pat_idx = (rng.next_int(2) == 0)
                            ? rng.next_int(static_cast<std::int32_t>(kBlockPatternCount))
                            : 0;
    }
    info.block_pattern_index = block_pat_idx;
    const PatternGrid& block_pat =
        patterns.blocks[static_cast<std::size_t>(block_pat_idx)];

    const std::int32_t hard_denom = (style.name == "OFFICE") ? 15 : 70;
    std::int32_t anim_seed = 0;

    for (std::int32_t c = 0; c < 19; ++c) {
        for (std::int32_t r = 0; r < 9; ++r) {
            const std::int32_t normal_roll = rng.next_int(100000);
            const std::int32_t stack_count =
                block_pat[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)];
            for (std::int32_t h = 0; h < stack_count; ++h) {
                const double z = static_cast<double>(c * 400 + 300);
                if (stack_count == 1 && !style.bk_hard.empty() && rng.next_int(hard_denom) == 0) {
                    const std::int32_t hard_id =
                        pick_from_list(style.bk_hard, rng.next_int(100000), 0);
                    try_add_block_to_tile(
                        grid[static_cast<std::size_t>(c + 1)][static_cast<std::size_t>(r + 1)],
                        make_block_hard(hard_id, z));
                } else if (!style.bk_normal.empty()) {
                    const std::int32_t norm_id = pick_from_list(style.bk_normal, normal_roll, 0);
                    try_add_block_to_tile(
                        grid[static_cast<std::size_t>(c + 1)][static_cast<std::size_t>(r + 1)],
                        make_block_normal(norm_id, anim_seed++, z));
                }
            }
        }
    }

    place_random_bombs(rng.next_int(4) + 5, grid, rng);

    if (rng.next_int(6) == 0 && key_items.is_equipped(19U)) {
        place_random_single_block(BlockKind::PlusItem, 1, grid, rng);
    }

    if (mode == SinglePlayMode::Panic || (stage >= 3 && rng.next_int(3) == 0)) {
        std::int32_t minus_count = 1;
        if (mode == SinglePlayMode::Trial && stage > 19 && rng.next_int(26) == 0) {
            minus_count = 10;
        } else if (rng.next_int(10) == 0) {
            minus_count = rng.next_int(3) + 1;
        }
        place_random_single_block(BlockKind::MinusItem, minus_count, grid, rng);
    }

    if ((style.name == "GARDEN" || style.name == "SHED") && rng.next_int(3) == 0) {
        place_random_single_block(BlockKind::Goki, 1, grid, rng, &info.stage_had_goki);
    }

    const std::int32_t marble_count = (mode == SinglePlayMode::Gun) ? 2 : 1;
    place_random_single_block(BlockKind::Marble, marble_count, grid, rng);
    return info;
}

}  // namespace smashset
