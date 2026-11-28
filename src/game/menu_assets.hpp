#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "core/bitmap_font.hpp"
#include "core/bmp_loader.hpp"
#include "core/framebuffer.hpp"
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

/// Draws a high-contrast selection frame around the active Key Item hotbar slot for gamepad users.
inline void draw_hotbar_slot_highlight(Framebuffer& fb,
                                       std::optional<std::size_t> highlighted_slot) noexcept {
    if (!highlighted_slot.has_value() || *highlighted_slot >= kKeyItemSlotCount) {
        return;
    }
    const std::size_t slot = *highlighted_slot;
    const std::int32_t gap = (slot >= 4U) ? 15 : 0;
    const std::int32_t slot_x = 330 + gap + static_cast<std::int32_t>(slot) * 36;
    constexpr std::int32_t kSlotY = 16;
    constexpr Color32 kBorderShadow{0, 0, 0, 255};
    constexpr Color32 kBorderHighlight{255, 255, 80, 255};

    fb.fill_rect(Rect{slot_x - 3, kSlotY - 3, 42, 1}, kBorderShadow);
    fb.fill_rect(Rect{slot_x - 3, kSlotY + 38, 42, 1}, kBorderShadow);
    fb.fill_rect(Rect{slot_x - 3, kSlotY - 3, 1, 42}, kBorderShadow);
    fb.fill_rect(Rect{slot_x + 38, kSlotY - 3, 1, 42}, kBorderShadow);

    fb.fill_rect(Rect{slot_x - 2, kSlotY - 2, 40, 2}, kBorderHighlight);
    fb.fill_rect(Rect{slot_x - 2, kSlotY + 36, 40, 2}, kBorderHighlight);
    fb.fill_rect(Rect{slot_x - 2, kSlotY - 2, 2, 40}, kBorderHighlight);
    fb.fill_rect(Rect{slot_x + 36, kSlotY - 2, 2, 40}, kBorderHighlight);
}

}  // namespace smashset
