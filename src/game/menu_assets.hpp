#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "core/bitmap_font.hpp"
#include "core/bmp_loader.hpp"
#include "core/key_item_set.hpp"

namespace smashset {

inline constexpr std::size_t kBackgroundTileCount = 40;
inline constexpr std::size_t kMenuFontCount = 4;

/// Holds loaded UI/background images, Key Item sprites, and bitmap fonts for menu scenes.
struct MenuAssets {
    std::optional<BmpImage> title_logo;
    std::optional<BmpImage> panel1;
    std::optional<BmpImage> panel2;
    std::optional<BmpImage> panel3;
    std::optional<BmpImage> window_bg;
    std::optional<BmpImage> window_h;
    std::optional<BmpImage> window_v;
    std::optional<BmpImage> win_corner;
    std::optional<BmpImage> bg_default;
    std::array<std::optional<BmpImage>, kBackgroundTileCount> bg_tiles;
    std::array<BitmapFont, kMenuFontCount> menu_fonts;  // Font1..Font4.
    BitmapFont mini_font;                               // FontMini.
    BitmapFont font_m1;                                 // FontM1 (CVsHud in VS scenes).

    std::optional<BmpImage> floor_default;
    std::optional<BmpImage> floor_normal00;
    std::optional<BmpImage> floor_keyitem_tile;
    std::optional<BmpImage> key_item_null_slot;
    std::optional<BmpImage> key_item_cursor;
    std::array<std::optional<BmpImage>, kKeyItemCount> key_item_icons;
    std::array<std::optional<BmpImage>, kKeyItemCount> key_item_equipped_icons;

    [[nodiscard]] const BmpImage* resolve_bg_tile(std::size_t index) const noexcept {
        if (index < bg_tiles.size() && bg_tiles[index].has_value()) {
            return &(*bg_tiles[index]);
        }
        if (bg_default.has_value()) {
            return &(*bg_default);
        }
        for (const auto& tile : bg_tiles) {
            if (tile.has_value()) {
                return &(*tile);
            }
        }
        return nullptr;
    }

    [[nodiscard]] bool has_core_menu_assets() const noexcept {
        return title_logo.has_value() && window_bg.has_value() && window_h.has_value() &&
               window_v.has_value() && win_corner.has_value() && menu_fonts[0].valid() &&
               menu_fonts[1].valid() && mini_font.valid() && resolve_bg_tile(0) != nullptr;
    }
};

}  // namespace smashset
