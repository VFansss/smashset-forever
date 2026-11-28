#include "core/key_item_set.hpp"

#include <string>

#include "core/binary_io.hpp"

namespace smashset {

bool KeyItemSet::is_owned(std::size_t item_index) const noexcept {
    return item_index < kKeyItemCount && owned_counts[item_index] > 0;
}

std::optional<std::size_t> KeyItemSet::find_equipped_slot(
    std::size_t item_index) const noexcept {
    if (item_index >= kKeyItemCount) {
        return std::nullopt;
    }
    const auto target = static_cast<std::int32_t>(item_index);
    for (std::size_t slot = 0; slot < kKeyItemSlotCount; ++slot) {
        if (equipped_slots[slot] == target) {
            return slot;
        }
    }
    return std::nullopt;
}

bool KeyItemSet::is_equipped(std::size_t item_index) const noexcept {
    return find_equipped_slot(item_index).has_value();
}

bool KeyItemSet::assign_to_slot(std::size_t slot_index, std::size_t item_index) noexcept {
    if (slot_index >= kKeyItemSlotCount || !is_owned(item_index)) {
        return false;
    }

    const auto item_i32 = static_cast<std::int32_t>(item_index);
    const std::int32_t existing_in_target = equipped_slots[slot_index];
    const auto previous_slot = find_equipped_slot(item_index);

    if (existing_in_target == -1) {
        if (previous_slot.has_value()) {
            equipped_slots[*previous_slot] = -1;
        }
        equipped_slots[slot_index] = item_i32;
        return true;
    }

    if (previous_slot.has_value()) {
        if (*previous_slot == slot_index) {
            // Re-pressing an item's own slot unequips it.
            equipped_slots[slot_index] = -1;
        } else {
            // Re-assigning to another occupied slot swaps their items.
            equipped_slots[*previous_slot] = existing_in_target;
            equipped_slots[slot_index] = item_i32;
        }
        return true;
    }

    equipped_slots[slot_index] = item_i32;
    return true;
}

void KeyItemSet::unlock_all_max() noexcept {
    for (std::size_t i = 0; i < kKeyItemCount; ++i) {
        owned_counts[i] = kKeyItemCatalog[i].max_count;
    }
}

KeyItemSet default_key_item_set() noexcept {
    return KeyItemSet{};
}

Result<KeyItemSet> parse_key_item_set(std::span<const std::uint8_t> bytes) {
    if (bytes.size() != kKeyItemSetByteSize) {
        return Result<KeyItemSet>::failure("Invalid KeyItemSet size (expected 169 bytes, got " +
                                           std::to_string(bytes.size()) + ").");
    }

    const std::int32_t item_count = detail::read_le_i32(bytes, 4U);
    if (item_count != static_cast<std::int32_t>(kKeyItemCount)) {
        return Result<KeyItemSet>::failure("Invalid KeyItemSet item count (expected 30, got " +
                                           std::to_string(item_count) + ").");
    }

    KeyItemSet out;
    out.version = detail::read_le_i32(bytes, 0U);

    for (std::size_t i = 0; i < kKeyItemCount; ++i) {
        const std::int32_t count = detail::read_le_i32(bytes, 8U + i * 4U);
        out.owned_counts[i] = count < 0 ? 0 : count;
    }

    for (std::size_t slot = 0; slot < kKeyItemSlotCount; ++slot) {
        const std::int32_t item = detail::read_le_i32(bytes, 0x80U + slot * 4U);
        out.equipped_slots[slot] =
            (item >= 0 && item < static_cast<std::int32_t>(kKeyItemCount)) ? item : -1;
    }

    for (std::size_t i = 0; i < kKeyItemHiddenFlagCount; ++i) {
        out.hidden_barrier_found[i] = bytes[0xA0U + i];
        out.hidden_recover3_found[i] = bytes[0xA3U + i];
        out.hidden_machinegun_found[i] = bytes[0xA6U + i];
    }

    return Result<KeyItemSet>::success(out);
}

std::array<std::uint8_t, kKeyItemSetByteSize> serialize_key_item_set(
    const KeyItemSet& set) noexcept {
    std::array<std::uint8_t, kKeyItemSetByteSize> out{};
    const std::span<std::uint8_t> out_span(out);

    detail::write_le_i32(out_span, 0U, set.version);
    detail::write_le_i32(out_span, 4U, static_cast<std::int32_t>(kKeyItemCount));

    for (std::size_t i = 0; i < kKeyItemCount; ++i) {
        detail::write_le_i32(out_span, 8U + i * 4U, set.owned_counts[i]);
    }

    for (std::size_t slot = 0; slot < kKeyItemSlotCount; ++slot) {
        const std::int32_t raw_slot = set.equipped_slots[slot];
        const std::int32_t clamped =
            (raw_slot >= 0 && raw_slot < static_cast<std::int32_t>(kKeyItemCount)) ? raw_slot : -1;
        detail::write_le_i32(out_span, 0x80U + slot * 4U, clamped);
    }

    for (std::size_t i = 0; i < kKeyItemHiddenFlagCount; ++i) {
        out[0xA0U + i] = set.hidden_barrier_found[i];
        out[0xA3U + i] = set.hidden_recover3_found[i];
        out[0xA6U + i] = set.hidden_machinegun_found[i];
    }

    return out;
}

Result<KeyItemSet> load_key_item_set_from_file(const std::filesystem::path& path) {
    auto bytes = detail::read_binary_file(path, "KeyItemSet");
    if (!bytes.ok()) {
        return Result<KeyItemSet>::failure(bytes.error());
    }
    return parse_key_item_set(bytes.value());
}

Result<bool> save_key_item_set_to_file(const std::filesystem::path& path, const KeyItemSet& set) {
    const auto bytes = serialize_key_item_set(set);
    return detail::write_binary_file(path, bytes, "KeyItemSet");
}

}  // namespace smashset
