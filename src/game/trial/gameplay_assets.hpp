#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "core/asset_locator.hpp"
#include "core/asset_source.hpp"
#include "core/bitmap_font.hpp"
#include "core/bmp_loader.hpp"

namespace smashset {

inline constexpr std::size_t kFallingItemCount = 15;
inline constexpr std::size_t kFloorNormalVariantCount = 10;
inline constexpr std::size_t kWallVariantCount = 13;
inline constexpr std::size_t kBlockNormalVariantCount = 55;
inline constexpr std::size_t kBlockHardVariantCount = 10;
inline constexpr std::size_t kMarbleVariantCount = 4;

/// Holds loaded gameplay sprites and bitmap fonts for single-player / TRIAL scenes.
struct GameplayAssets {
    bool loaded = false;

    BitmapFont font_m1;
    BitmapFont font_m2;
    std::optional<BmpImage> game_clear;

    std::optional<BmpImage> ball;
    std::optional<BmpImage> big_ball;
    std::optional<BmpImage> bullet;
    std::optional<BmpImage> bar_p1_b;
    std::optional<BmpImage> bar_p1_m;
    std::optional<BmpImage> bar_p1_f;
    std::optional<BmpImage> sight_p1;
    std::optional<BmpImage> blind;
    std::optional<BmpImage> stop;
    std::optional<BmpImage> lock_p1;
    std::optional<BmpImage> pinch;

    // P2 Versus assets
    std::optional<BmpImage> bar_p2_b;
    std::optional<BmpImage> bar_p2_m;
    std::optional<BmpImage> bar_p2_f;
    std::optional<BmpImage> sight_p2;
    std::optional<BmpImage> lock_p2;

    std::optional<BmpImage> gauge_base;
    std::optional<BmpImage> gauge_clipper;
    std::optional<BmpImage> gauge_barrier;
    std::optional<BmpImage> gauge_machine_gun;
    std::optional<BmpImage> gauge_blind;
    std::optional<BmpImage> gauge_switch;
    std::optional<BmpImage> gauge_stop;
    std::optional<BmpImage> gauge_lock;

    std::optional<BmpImage> floor_default;
    std::array<std::optional<BmpImage>, kFloorNormalVariantCount> floor_normal;
    std::optional<BmpImage> burn;
    std::optional<BmpImage> floor_life_p1_on;
    std::optional<BmpImage> floor_life_p1_off;
    std::optional<BmpImage> floor_life_p2_on;
    std::optional<BmpImage> floor_life_p2_off;

    std::optional<BmpImage> slider_p1;
    std::optional<BmpImage> slider_p1_barrier;
    std::optional<BmpImage> slider_p2;
    std::optional<BmpImage> slider_p2_barrier;

    std::optional<BmpImage> wall_default;
    std::array<std::optional<BmpImage>, kWallVariantCount> wall;
    std::optional<BmpImage> falling_ryman;

    std::optional<BmpImage> block_default;
    std::array<std::optional<BmpImage>, kBlockNormalVariantCount> block_normal;
    std::array<std::optional<BmpImage>, kBlockHardVariantCount> block_hard;
    std::optional<BmpImage> block_bomb;
    std::optional<BmpImage> block_plus_item;
    std::optional<BmpImage> block_minus_item;
    std::optional<BmpImage> block_goki;
    std::optional<BmpImage> block_item_box;
    std::array<std::optional<BmpImage>, kMarbleVariantCount> marble;
    std::optional<BmpImage> shadow_block;
    std::optional<BmpImage> shadow_marble;

    std::array<std::optional<BmpImage>, kFallingItemCount> item_icons;

    std::optional<BmpImage> effect_star1;
    std::optional<BmpImage> effect_star2;
    std::optional<BmpImage> effect_star3;
    std::optional<BmpImage> effect_spark;
    std::optional<BmpImage> effect_clock1;
    std::optional<BmpImage> effect_clock2;
    std::optional<BmpImage> effect_cursor1;
    std::optional<BmpImage> effect_cursor2;
    std::optional<BmpImage> effect_ready_go;
    std::optional<BmpImage> effect_ryman;

    std::array<std::optional<BmpImage>, 4> big_eye;
    std::optional<BmpImage> shadow_big_eye;
    std::optional<BmpImage> small_eye;
    std::optional<BmpImage> shadow_small_eye;
    std::array<std::optional<BmpImage>, 3> ryman;
    std::optional<BmpImage> ryman4;
    std::optional<BmpImage> ryman4_wait;
    std::array<std::optional<BmpImage>, 2> ufo;
    std::optional<BmpImage> shadow_ufo;
    std::array<std::optional<BmpImage>, 2> gray;
    std::optional<BmpImage> goki;

    [[nodiscard]] const BmpImage* resolve_floor(std::int32_t id) const noexcept;
    [[nodiscard]] const BmpImage* resolve_wall(std::int32_t id) const noexcept;
    [[nodiscard]] const BmpImage* resolve_block_normal(std::int32_t id) const noexcept;
    [[nodiscard]] const BmpImage* resolve_block_hard(std::int32_t id) const noexcept;
    [[nodiscard]] const BmpImage* resolve_gauge_fill(std::size_t gauge_idx) const noexcept;
};

[[nodiscard]] GameplayAssets load_gameplay_assets(const IAssetSource& source);
[[nodiscard]] GameplayAssets load_gameplay_assets(const AssetLocator& locator);

}  // namespace smashset
