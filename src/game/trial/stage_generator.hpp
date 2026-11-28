#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "core/key_item_set.hpp"
#include "core/palette_config.hpp"
#include "core/stage_patterns.hpp"
#include "game/trial/gameplay_assets.hpp"
#include "game/trial/trial_types.hpp"
#include "translations/text_keys.hpp"

namespace smashset {

struct StageGenerationOutput {
    std::int32_t style_index = 0;
    std::int32_t floor_pattern_index = 0;
    std::int32_t block_pattern_index = 0;
    std::int32_t bonus_case = -1;
    std::int32_t boss_id = -1;
    bool is_boss_stage = false;
    bool is_bonus_stage = false;
    bool stage_had_goki = false;
    std::vector<TextKey> stage_logs;
};

[[nodiscard]] std::vector<StageStyle> default_stage_styles();

[[nodiscard]] Block make_block_normal(std::int32_t variant_id,
                                      std::int32_t anim_seed,
                                      double initial_z) noexcept;
[[nodiscard]] Block make_block_hard(std::int32_t variant_id, double initial_z) noexcept;
[[nodiscard]] Block make_block_bomb(TrialRng& rng, double initial_z) noexcept;
[[nodiscard]] Block make_block_plus_item(double initial_z) noexcept;
[[nodiscard]] Block make_block_minus_item(double initial_z) noexcept;
[[nodiscard]] Block make_block_goki(double initial_z) noexcept;
[[nodiscard]] Block make_block_marble(std::int32_t hp_index, double initial_z) noexcept;

/// Attempts to push a block onto tile's stack respecting no_stack_above (0x0043482c).
bool try_add_block_to_tile(FieldTile& tile, Block block) noexcept;

[[nodiscard]] EnemyEntity make_enemy(EnemyKind kind,
                                     double x,
                                     double y,
                                     TrialRng& rng) noexcept;

[[nodiscard]] StageGenerationOutput generate_trial_stage(
    std::int32_t stage,
    const std::vector<StageStyle>& styles,
    const StagePatterns& patterns,
    const KeyItemSet& key_items,
    TrialRng& rng,
    std::array<std::array<FieldTile, kFieldRows>, kFieldCols>& grid,
    std::vector<EnemyEntity>& enemies_out,
    SinglePlayMode mode = SinglePlayMode::Trial);

}  // namespace smashset
