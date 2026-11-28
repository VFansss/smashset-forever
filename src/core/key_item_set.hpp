#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>

#include "core/types.hpp"
#include "translations/text_keys.hpp"

namespace smashset {

inline constexpr std::size_t kKeyItemCount = 30;
inline constexpr std::size_t kKeyItemSlotCount = 8;
inline constexpr std::size_t kKeyItemHiddenFlagCount = 3;
inline constexpr std::size_t kKeyItemSetByteSize = 169;
inline constexpr std::int32_t kDefaultKeyItemSetVersion = 19;

/// Static specification of one of the 30 Key Items in SmashSet's catalog order (0x004226e0).
struct KeyItemMetadata {
    std::string_view asset_stem;
    std::int32_t max_count = 1;
    bool is_passive = false;
    TextKey title_key = TextKey::KeyItemTitleBarrier;
    TextKey desc_line1 = TextKey::KeyItemDescBarrier1;
    std::optional<TextKey> desc_line2;
    std::optional<TextKey> desc_line3;
    std::optional<TextKey> note_key;
    std::uint8_t blanks_after_desc = 1;
};

inline constexpr std::array<KeyItemMetadata, kKeyItemCount> kKeyItemCatalog{{
    {"Barrier", 3, false, TextKey::KeyItemTitleBarrier, TextKey::KeyItemDescBarrier1,
     TextKey::KeyItemDescBarrier2, std::nullopt, std::nullopt, 2},
    {"Recover1", 5, false, TextKey::KeyItemTitleRecover1, TextKey::KeyItemDescRecover1_1,
     std::nullopt, std::nullopt, std::nullopt, 3},
    {"Recover3", 3, false, TextKey::KeyItemTitleRecover3, TextKey::KeyItemDescRecover3_1,
     std::nullopt, std::nullopt, std::nullopt, 3},
    {"Quick", 5, false, TextKey::KeyItemTitleQuick, TextKey::KeyItemDescQuick1,
     TextKey::KeyItemDescQuick2, std::nullopt, std::nullopt, 2},
    {"Long", 5, false, TextKey::KeyItemTitleLong, TextKey::KeyItemDescLong1,
     TextKey::KeyItemDescLong2, std::nullopt, std::nullopt, 2},
    {"MachineGun", 3, false, TextKey::KeyItemTitleMachineGun, TextKey::KeyItemDescMachineGun1,
     TextKey::KeyItemDescMachineGun2, std::nullopt, std::nullopt, 2},

    {"Death", 6, true, TextKey::KeyItemTitleDeath, TextKey::KeyItemDescDeath1,
     TextKey::KeyItemDescDeath2, std::nullopt, TextKey::KeyItemNoteAutoReflect, 1},
    {"Damage1", 6, true, TextKey::KeyItemTitleDamage1, TextKey::KeyItemDescDamage1_1,
     TextKey::KeyItemDescDamage1_2, std::nullopt, TextKey::KeyItemNoteAutoReflect, 1},
    {"Damage3", 6, true, TextKey::KeyItemTitleDamage3, TextKey::KeyItemDescDamage3_1,
     TextKey::KeyItemDescDamage3_2, std::nullopt, TextKey::KeyItemNoteAutoReflect, 1},
    {"Slow", 6, true, TextKey::KeyItemTitleSlow, TextKey::KeyItemDescSlow1,
     TextKey::KeyItemDescSlow2, std::nullopt, TextKey::KeyItemNoteAutoReflect, 1},
    {"Short", 6, true, TextKey::KeyItemTitleShort, TextKey::KeyItemDescShort1,
     TextKey::KeyItemDescShort2, std::nullopt, TextKey::KeyItemNoteAutoReflect, 1},
    {"Blind", 6, true, TextKey::KeyItemTitleBlind, TextKey::KeyItemDescBlind1,
     TextKey::KeyItemDescBlind2, std::nullopt, TextKey::KeyItemNoteAutoReflect, 1},
    {"Switch", 6, true, TextKey::KeyItemTitleSwitch, TextKey::KeyItemDescSwitch1,
     TextKey::KeyItemDescSwitch2, std::nullopt, TextKey::KeyItemNoteAutoReflect, 1},
    {"Stop", 6, true, TextKey::KeyItemTitleStop, TextKey::KeyItemDescStop1,
     TextKey::KeyItemDescStop2, std::nullopt, TextKey::KeyItemNoteAutoReflect, 1},
    {"Lock", 6, true, TextKey::KeyItemTitleLock, TextKey::KeyItemDescLock1,
     TextKey::KeyItemDescLock2, std::nullopt, TextKey::KeyItemNoteAutoReflect, 1},

    {"StagePass", 4, false, TextKey::KeyItemTitleStagePass, TextKey::KeyItemDescStagePass1,
     TextKey::KeyItemDescStagePass2, std::nullopt, TextKey::KeyItemNoteNoBoss, 1},
    {"Init", 2, false, TextKey::KeyItemTitleInit, TextKey::KeyItemDescInit1,
     TextKey::KeyItemDescInit2, std::nullopt, std::nullopt, 2},
    {"Clean", 9, false, TextKey::KeyItemTitleClean, TextKey::KeyItemDescClean1,
     TextKey::KeyItemDescClean2, TextKey::KeyItemDescClean3, std::nullopt, 1},
    {"BallBomb", 25, false, TextKey::KeyItemTitleBallBomb, TextKey::KeyItemDescBallBomb1,
     TextKey::KeyItemDescBallBomb2, std::nullopt, std::nullopt, 2},

    {"Present", 1, true, TextKey::KeyItemTitlePresent, TextKey::KeyItemDescPresent1,
     TextKey::KeyItemDescPresent2, std::nullopt, TextKey::KeyItemNotePassive, 1},
    {"ShortCut", 1, true, TextKey::KeyItemTitleShortCut, TextKey::KeyItemDescShortCut1,
     TextKey::KeyItemDescShortCut2, std::nullopt, TextKey::KeyItemNotePassive, 1},
    {"BallMiss", 1, true, TextKey::KeyItemTitleBallMiss, TextKey::KeyItemDescBallMiss1,
     TextKey::KeyItemDescBallMiss2, std::nullopt, TextKey::KeyItemNotePassive, 1},
    {"ItemMiss", 1, true, TextKey::KeyItemTitleItemMiss, TextKey::KeyItemDescItemMiss1,
     TextKey::KeyItemDescItemMiss2, std::nullopt, TextKey::KeyItemNotePassive, 1},
    {"BigBall", 1, true, TextKey::KeyItemTitleBigBall, TextKey::KeyItemDescBigBall1,
     std::nullopt, std::nullopt, TextKey::KeyItemNotePassive, 2},
    {"2ndBall", 1, true, TextKey::KeyItemTitle2ndBall, TextKey::KeyItemDesc2ndBall1,
     TextKey::KeyItemDesc2ndBall2, std::nullopt, TextKey::KeyItemNotePassive, 1},
    {"SlowBall", 1, true, TextKey::KeyItemTitleSlowBall, TextKey::KeyItemDescSlowBall1,
     std::nullopt, std::nullopt, TextKey::KeyItemNotePassive, 2},

    {"UFO", 1, true, TextKey::KeyItemTitleUfo, TextKey::KeyItemDescUfo1,
     TextKey::KeyItemNoteTrophy, std::nullopt, std::nullopt, 2},
    {"Eye", 1, true, TextKey::KeyItemTitleEye, TextKey::KeyItemDescEye1,
     TextKey::KeyItemNoteTrophy, std::nullopt, std::nullopt, 2},
    {"Ryman", 1, true, TextKey::KeyItemTitleRyman, TextKey::KeyItemDescRyman1,
     TextKey::KeyItemNoteTrophy, std::nullopt, std::nullopt, 2},
    {"End", 1, true, TextKey::KeyItemTitleEnd, TextKey::KeyItemDescEnd1,
     TextKey::KeyItemNoteTrophy, std::nullopt, std::nullopt, 2},
}};

/// Persistent inventory and 8-slot hotbar matching Save/KeyItemSet.sav (169 bytes, 0x00423e11).
struct KeyItemSet {
    std::int32_t version = kDefaultKeyItemSetVersion;
    std::array<std::int32_t, kKeyItemCount> owned_counts{};
    std::array<std::int32_t, kKeyItemSlotCount> equipped_slots{-1, -1, -1, -1, -1, -1, -1, -1};
    std::array<std::uint8_t, kKeyItemHiddenFlagCount> hidden_barrier_found{};
    std::array<std::uint8_t, kKeyItemHiddenFlagCount> hidden_recover3_found{};
    std::array<std::uint8_t, kKeyItemHiddenFlagCount> hidden_machinegun_found{};

    [[nodiscard]] bool is_owned(std::size_t item_index) const noexcept;
    [[nodiscard]] std::optional<std::size_t> find_equipped_slot(
        std::size_t item_index) const noexcept;
    [[nodiscard]] bool is_equipped(std::size_t item_index) const noexcept;

    /// Equips, moves, swaps, or unequips item_index on slot_index matching 0x0042454f.
    bool assign_to_slot(std::size_t slot_index, std::size_t item_index) noexcept;

    /// Grants maximum stack count for every catalog item (used in memory by debug unlock mode).
    void unlock_all_max() noexcept;

    bool operator==(const KeyItemSet&) const = default;
};

[[nodiscard]] KeyItemSet default_key_item_set() noexcept;
[[nodiscard]] Result<KeyItemSet> parse_key_item_set(std::span<const std::uint8_t> bytes);
[[nodiscard]] std::array<std::uint8_t, kKeyItemSetByteSize> serialize_key_item_set(
    const KeyItemSet& set) noexcept;
[[nodiscard]] Result<KeyItemSet> load_key_item_set_from_file(const std::filesystem::path& path);
[[nodiscard]] Result<bool> save_key_item_set_to_file(const std::filesystem::path& path,
                                                     const KeyItemSet& set);

}  // namespace smashset
