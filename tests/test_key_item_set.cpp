#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <system_error>
#include <vector>

#include "core/key_item_set.hpp"
#include "test_harness.hpp"

namespace {

struct TempDirGuard {
    std::filesystem::path path;

    explicit TempDirGuard(std::filesystem::path p) : path(std::move(p)) {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        std::filesystem::create_directories(path, ec);
    }

    ~TempDirGuard() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

}  // namespace

TEST_CASE("KeyItemSet defaults match 169-byte SmashSet specification and round-trip cleanly") {
    const smashset::KeyItemSet defaults = smashset::default_key_item_set();
    CHECK(defaults.version == 19);
    for (std::size_t i = 0; i < smashset::kKeyItemCount; ++i) {
        CHECK(defaults.owned_counts[i] == 0);
    }
    for (std::size_t s = 0; s < smashset::kKeyItemSlotCount; ++s) {
        CHECK(defaults.equipped_slots[s] == -1);
    }

    const auto bytes = smashset::serialize_key_item_set(defaults);
    CHECK(bytes.size() == smashset::kKeyItemSetByteSize);

    const auto parsed = smashset::parse_key_item_set(bytes);
    REQUIRE(parsed.ok());
    CHECK(parsed.value() == defaults);
}

TEST_CASE("KeyItemSet rejects bad sizes or item counts and normalizes invalid slots") {
    const std::vector<std::uint8_t> too_short(168, 0U);
    const std::vector<std::uint8_t> too_long(170, 0U);
    CHECK(!smashset::parse_key_item_set(too_short).ok());
    CHECK(!smashset::parse_key_item_set(too_long).ok());

    auto bad_count = smashset::serialize_key_item_set(smashset::default_key_item_set());
    bad_count[4] = 29U;
    CHECK(!smashset::parse_key_item_set(bad_count).ok());

    smashset::KeyItemSet custom = smashset::default_key_item_set();
    custom.owned_counts[0] = 3;
    custom.owned_counts[18] = 12;
    custom.equipped_slots[0] = 0;
    custom.equipped_slots[7] = 18;
    custom.hidden_barrier_found = {1U, 0U, 1U};
    custom.hidden_recover3_found = {0U, 1U, 0U};
    custom.hidden_machinegun_found = {1U, 1U, 0U};

    auto raw = smashset::serialize_key_item_set(custom);
    // Inject out-of-range slot index 99 in slot 2 and -5 in slot 3.
    raw[0x80U + 2U * 4U] = 99U;
    raw[0x80U + 3U * 4U] = 0xFBU;
    raw[0x80U + 3U * 4U + 1U] = 0xFFU;
    raw[0x80U + 3U * 4U + 2U] = 0xFFU;
    raw[0x80U + 3U * 4U + 3U] = 0xFFU;

    const auto parsed = smashset::parse_key_item_set(raw);
    REQUIRE(parsed.ok());
    CHECK(parsed.value().owned_counts[0] == 3);
    CHECK(parsed.value().owned_counts[18] == 12);
    CHECK(parsed.value().equipped_slots[0] == 0);
    CHECK(parsed.value().equipped_slots[2] == -1);
    CHECK(parsed.value().equipped_slots[3] == -1);
    CHECK(parsed.value().equipped_slots[7] == 18);
    CHECK(parsed.value().hidden_barrier_found == custom.hidden_barrier_found);
    CHECK(parsed.value().hidden_recover3_found == custom.hidden_recover3_found);
    CHECK(parsed.value().hidden_machinegun_found == custom.hidden_machinegun_found);
}

TEST_CASE("KeyItemSet assign_to_slot supports equip, move, swap, unequip, and replace") {
    smashset::KeyItemSet set = smashset::default_key_item_set();

    // Unowned items cannot be assigned.
    CHECK(!set.assign_to_slot(0, 0));
    CHECK(set.equipped_slots[0] == -1);

    set.owned_counts[0] = 2;   // Barrier
    set.owned_counts[5] = 1;   // MachineGun
    set.owned_counts[15] = 4;  // StagePass

    // Equip Barrier -> slot 0.
    CHECK(set.assign_to_slot(0, 0));
    CHECK(set.equipped_slots[0] == 0);
    CHECK(set.is_equipped(0));

    // Assign Barrier to empty slot 3 -> moves from slot 0 to slot 3.
    CHECK(set.assign_to_slot(3, 0));
    CHECK(set.equipped_slots[0] == -1);
    CHECK(set.equipped_slots[3] == 0);

    // Equip MachineGun -> slot 1.
    CHECK(set.assign_to_slot(1, 5));
    CHECK(set.equipped_slots[1] == 5);

    // Assign Barrier (in slot 3) onto occupied slot 1 (MachineGun) -> swaps slots 1 & 3.
    CHECK(set.assign_to_slot(1, 0));
    CHECK(set.equipped_slots[1] == 0);
    CHECK(set.equipped_slots[3] == 5);

    // Re-assign Barrier onto its own slot 1 -> unequips it.
    CHECK(set.assign_to_slot(1, 0));
    CHECK(set.equipped_slots[1] == -1);
    CHECK(!set.is_equipped(0));

    // Assign unequipped StagePass onto occupied slot 3 (MachineGun) -> replaces it.
    CHECK(set.assign_to_slot(3, 15));
    CHECK(set.equipped_slots[3] == 15);
    CHECK(!set.is_equipped(5));

    // unlock_all_max populates every catalog item to its verified max stack count.
    set.unlock_all_max();
    for (std::size_t i = 0; i < smashset::kKeyItemCount; ++i) {
        CHECK(set.owned_counts[i] == smashset::kKeyItemCatalog[i].max_count);
    }
}

TEST_CASE("KeyItemSet file save and load round-trip in isolated temp directory") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() /
                           "smashset_forever_key_item_set_test");
    const auto sav_path = tmp.path / "Save" / "KeyItemSet.sav";

    smashset::KeyItemSet set = smashset::default_key_item_set();
    set.owned_counts[4] = 5;
    set.assign_to_slot(2, 4);
    set.hidden_recover3_found[1] = 1U;

    const auto saved = smashset::save_key_item_set_to_file(sav_path, set);
    REQUIRE(saved.ok());
    CHECK(std::filesystem::file_size(sav_path) == smashset::kKeyItemSetByteSize);

    const auto loaded = smashset::load_key_item_set_from_file(sav_path);
    REQUIRE(loaded.ok());
    CHECK(loaded.value() == set);
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("KeyItemSet parses local _original_gamefiles Save/KeyItemSet.sav when present") {
    const std::filesystem::path sav_path =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "Save" /
        "KeyItemSet.sav";
    if (!std::filesystem::exists(sav_path)) {
        std::cout << "  [SKIP] _original_gamefiles/Save/KeyItemSet.sav not present.\n";
        return;
    }

    const auto res = smashset::load_key_item_set_from_file(sav_path);
    REQUIRE(res.ok());
    CHECK(res.value().version == 19);
}
#endif
