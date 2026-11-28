#include "game/trial/gameplay_assets.hpp"

#include <cstdio>
#include <string_view>
#include <utility>

#include "core/palette_config.hpp"

namespace smashset {

namespace {

[[nodiscard]] std::optional<BmpImage> load_optional_bmp(const IAssetSource& source,
                                                        std::string_view rel_path) {
    const auto bytes = source.read_bytes(rel_path);
    if (!bytes.ok()) {
        return std::nullopt;
    }
    auto img = load_bmp_from_bytes(bytes.value());
    if (!img.ok()) {
        return std::nullopt;
    }
    return std::move(img.value());
}

void load_optional_font(const IAssetSource& source, std::string_view rel_path, BitmapFont& out) {
    auto img = load_optional_bmp(source, rel_path);
    if (img.has_value()) {
        out.load(std::move(*img));
    } else {
        out.reset();
    }
}

}  // namespace

const BmpImage* GameplayAssets::resolve_floor(std::int32_t id) const noexcept {
    if (id >= 0 && static_cast<std::size_t>(id) < floor_normal.size() &&
        floor_normal[static_cast<std::size_t>(id)].has_value()) {
        return &(*floor_normal[static_cast<std::size_t>(id)]);
    }
    return floor_default.has_value() ? &(*floor_default) : nullptr;
}

const BmpImage* GameplayAssets::resolve_wall(std::int32_t id) const noexcept {
    if (id >= 0 && static_cast<std::size_t>(id) < wall.size() &&
        wall[static_cast<std::size_t>(id)].has_value()) {
        return &(*wall[static_cast<std::size_t>(id)]);
    }
    return wall_default.has_value() ? &(*wall_default) : nullptr;
}

const BmpImage* GameplayAssets::resolve_block_normal(std::int32_t id) const noexcept {
    if (id >= 0 && static_cast<std::size_t>(id) < block_normal.size() &&
        block_normal[static_cast<std::size_t>(id)].has_value()) {
        return &(*block_normal[static_cast<std::size_t>(id)]);
    }
    return block_default.has_value() ? &(*block_default) : nullptr;
}

const BmpImage* GameplayAssets::resolve_block_hard(std::int32_t id) const noexcept {
    if (id >= 0 && static_cast<std::size_t>(id) < block_hard.size() &&
        block_hard[static_cast<std::size_t>(id)].has_value()) {
        return &(*block_hard[static_cast<std::size_t>(id)]);
    }
    return block_default.has_value() ? &(*block_default) : nullptr;
}

const BmpImage* GameplayAssets::resolve_gauge_fill(std::size_t gauge_idx) const noexcept {
    switch (gauge_idx) {
        case 0U: return gauge_barrier.has_value() ? &(*gauge_barrier) : nullptr;
        case 1U: return gauge_machine_gun.has_value() ? &(*gauge_machine_gun) : nullptr;
        case 2U: return gauge_blind.has_value() ? &(*gauge_blind) : nullptr;
        case 3U: return gauge_switch.has_value() ? &(*gauge_switch) : nullptr;
        case 4U: return gauge_stop.has_value() ? &(*gauge_stop) : nullptr;
        case 5U: return gauge_lock.has_value() ? &(*gauge_lock) : nullptr;
        default: return nullptr;
    }
}

GameplayAssets load_gameplay_assets(const IAssetSource& source) {
    GameplayAssets out;
    out.loaded = true;

    load_optional_font(source, "Data/BMP/FontM1.bmp", out.font_m1);
    load_optional_font(source, "Data/BMP/FontM2.bmp", out.font_m2);
    out.game_clear = load_optional_bmp(source, "Data/BMP/GameClear.bmp");

    out.ball = load_optional_bmp(source, "Data/BMP/Ball.bmp");
    out.big_ball = load_optional_bmp(source, "Data/BMP/BigBall.bmp");
    out.bullet = load_optional_bmp(source, "Data/BMP/Bullet.bmp");
    out.bar_p1_b = load_optional_bmp(source, "Data/BMP/Bar_P1B.bmp");
    out.bar_p1_m = load_optional_bmp(source, "Data/BMP/Bar_P1M.bmp");
    out.bar_p1_f = load_optional_bmp(source, "Data/BMP/Bar_P1F.bmp");
    out.sight_p1 = load_optional_bmp(source, "Data/BMP/SightP1.bmp");
    out.blind = load_optional_bmp(source, "Data/BMP/Blind.bmp");
    out.stop = load_optional_bmp(source, "Data/BMP/Stop.bmp");
    out.lock_p1 = load_optional_bmp(source, "Data/BMP/LockP1.bmp");
    out.pinch = load_optional_bmp(source, "Data/BMP/Pinch.bmp");

    out.bar_p2_b = load_optional_bmp(source, "Data/BMP/Bar_P2B.bmp");
    out.bar_p2_m = load_optional_bmp(source, "Data/BMP/Bar_P2M.bmp");
    out.bar_p2_f = load_optional_bmp(source, "Data/BMP/Bar_P2F.bmp");
    out.sight_p2 = load_optional_bmp(source, "Data/BMP/SightP2.bmp");
    out.lock_p2 = load_optional_bmp(source, "Data/BMP/LockP2.bmp");

    out.gauge_base = load_optional_bmp(source, "Data/BMP/GaugeBase.bmp");
    out.gauge_clipper = load_optional_bmp(source, "Data/BMP/GaugeClipper.bmp");
    out.gauge_barrier = load_optional_bmp(source, "Data/BMP/GaugeBarrier.bmp");
    out.gauge_machine_gun = load_optional_bmp(source, "Data/BMP/GaugeMachineGun.bmp");
    out.gauge_blind = load_optional_bmp(source, "Data/BMP/GaugeBlind.bmp");
    out.gauge_switch = load_optional_bmp(source, "Data/BMP/GaugeSwitch.bmp");
    out.gauge_stop = load_optional_bmp(source, "Data/BMP/GaugeStop.bmp");
    out.gauge_lock = load_optional_bmp(source, "Data/BMP/GaugeLock.bmp");

    out.floor_default = load_optional_bmp(source, "Data/BMP/Block/Floor_Default.bmp");
    for (std::size_t i = 0; i < out.floor_normal.size(); ++i) {
        char rel[64]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/Block/Floor_Normal%02zu.bmp", i);
        out.floor_normal[i] = load_optional_bmp(source, rel);
    }
    out.burn = load_optional_bmp(source, "Data/BMP/Block/Burn.bmp");
    out.floor_life_p1_on = load_optional_bmp(source, "Data/BMP/Block/Floor_LifeP1_ON.bmp");
    out.floor_life_p1_off = load_optional_bmp(source, "Data/BMP/Block/Floor_LifeP1_OFF.bmp");
    out.floor_life_p2_on = load_optional_bmp(source, "Data/BMP/Block/Floor_LifeP2_ON.bmp");
    out.floor_life_p2_off = load_optional_bmp(source, "Data/BMP/Block/Floor_LifeP2_OFF.bmp");

    out.slider_p1 = load_optional_bmp(source, "Data/BMP/Block/Slider_P1.bmp");
    out.slider_p1_barrier = load_optional_bmp(source, "Data/BMP/Block/Slider_P1_Barrier.bmp");
    out.slider_p2 = load_optional_bmp(source, "Data/BMP/Block/Slider_P2.bmp");
    out.slider_p2_barrier = load_optional_bmp(source, "Data/BMP/Block/Slider_P2_Barrier.bmp");

    out.wall_default = load_optional_bmp(source, "Data/BMP/Block/Wall_Default.bmp");
    for (std::size_t i = 0; i < out.wall.size(); ++i) {
        char rel[64]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/Block/Wall%02zu.bmp", i);
        out.wall[i] = load_optional_bmp(source, rel);
    }
    out.falling_ryman = load_optional_bmp(source, "Data/BMP/FallingRyman.bmp");

    out.block_default = load_optional_bmp(source, "Data/BMP/Block/Block_Default.bmp");
    for (std::size_t i = 0; i < out.block_normal.size(); ++i) {
        char rel[64]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/Block/Block_Normal%02zu.bmp", i);
        out.block_normal[i] = load_optional_bmp(source, rel);
    }
    for (std::size_t i = 0; i < out.block_hard.size(); ++i) {
        char rel[64]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/Block/Block_Hard%02zu.bmp", i);
        out.block_hard[i] = load_optional_bmp(source, rel);
    }
    out.block_bomb = load_optional_bmp(source, "Data/BMP/Block/Block_Bomb01.bmp");
    out.block_plus_item = load_optional_bmp(source, "Data/BMP/Block/Block_PlusItem01.bmp");
    out.block_minus_item = load_optional_bmp(source, "Data/BMP/Block/Block_MinusItem01.bmp");
    out.block_goki = load_optional_bmp(source, "Data/BMP/Block/Block_Goki.bmp");
    out.block_item_box = load_optional_bmp(source, "Data/BMP/Block/Block_ItemBox.bmp");
    for (std::size_t i = 0; i < out.marble.size(); ++i) {
        char rel[64]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/Block/Marble%02zu.bmp", i);
        out.marble[i] = load_optional_bmp(source, rel);
    }
    out.shadow_block = load_optional_bmp(source, "Data/BMP/Block/Shadow_Block.bmp");
    out.shadow_marble = load_optional_bmp(source, "Data/BMP/Block/Shadow_Marble.bmp");

    constexpr std::array<std::string_view, kFallingItemCount> kItemFiles{{
        "Data/BMP/Item/Item_Barrier.bmp",
        "Data/BMP/Item/Item_Recover1.bmp",
        "Data/BMP/Item/Item_Recover3.bmp",
        "Data/BMP/Item/Item_Quick.bmp",
        "Data/BMP/Item/Item_Long.bmp",
        "Data/BMP/Item/Item_MachineGun.bmp",
        "Data/BMP/Item/Item_Death.bmp",
        "Data/BMP/Item/Item_Damage1.bmp",
        "Data/BMP/Item/Item_Damage3.bmp",
        "Data/BMP/Item/Item_Slow.bmp",
        "Data/BMP/Item/Item_Short.bmp",
        "Data/BMP/Item/Item_Blind.bmp",
        "Data/BMP/Item/Item_Switch.bmp",
        "Data/BMP/Item/Item_Stop.bmp",
        "Data/BMP/Item/Item_Lock.bmp",
    }};
    for (std::size_t i = 0; i < kFallingItemCount; ++i) {
        out.item_icons[i] = load_optional_bmp(source, kItemFiles[i]);
    }

    out.effect_star1 = load_optional_bmp(source, "Data/BMP/Effect_Star1.bmp");
    out.effect_star2 = load_optional_bmp(source, "Data/BMP/Effect_Star2.bmp");
    out.effect_star3 = load_optional_bmp(source, "Data/BMP/Effect_Star3.bmp");
    out.effect_spark = load_optional_bmp(source, "Data/BMP/Effect_Spark.bmp");
    out.effect_clock1 = load_optional_bmp(source, "Data/BMP/Effect_Clock1.bmp");
    out.effect_clock2 = load_optional_bmp(source, "Data/BMP/Effect_Clock2.bmp");
    out.effect_cursor1 = load_optional_bmp(source, "Data/BMP/Effect_Cursor1.bmp");
    out.effect_cursor2 = load_optional_bmp(source, "Data/BMP/Effect_Cursor2.bmp");
    out.effect_ready_go = load_optional_bmp(source, "Data/BMP/Effect_ReadyGo.bmp");
    out.effect_ryman = load_optional_bmp(source, "Data/BMP/Effect_Ryman.bmp");

    for (std::size_t i = 0; i < 4U; ++i) {
        char rel[48]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/BigEye%zu.bmp", i + 1U);
        out.big_eye[i] = load_optional_bmp(source, rel);
    }
    out.shadow_big_eye = load_optional_bmp(source, "Data/BMP/Shadow_BigEye.bmp");
    out.small_eye = load_optional_bmp(source, "Data/BMP/SmallEye1.bmp");
    out.shadow_small_eye = load_optional_bmp(source, "Data/BMP/Shadow_SmallEye.bmp");
    for (std::size_t i = 0; i < 3U; ++i) {
        char rel[48]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/Ryman%zu.bmp", i + 1U);
        out.ryman[i] = load_optional_bmp(source, rel);
    }
    out.ryman4 = load_optional_bmp(source, "Data/BMP/Ryman4.bmp");
    out.ryman4_wait = load_optional_bmp(source, "Data/BMP/Ryman4_Wait.bmp");
    out.ufo[0] = load_optional_bmp(source, "Data/BMP/UFO1.bmp");
    out.ufo[1] = load_optional_bmp(source, "Data/BMP/UFO2.bmp");
    out.shadow_ufo = load_optional_bmp(source, "Data/BMP/Shadow_UFO.bmp");
    out.gray[0] = load_optional_bmp(source, "Data/BMP/Gray1.bmp");
    out.gray[1] = load_optional_bmp(source, "Data/BMP/Gray2.bmp");
    out.goki = load_optional_bmp(source, "Data/BMP/Goki.bmp");

    return out;
}

GameplayAssets load_gameplay_assets(const AssetLocator& locator) {
    const DirectoryAssetSource source(locator.data_root());
    return load_gameplay_assets(source);
}

}  // namespace smashset
