#include "game/trial/trial_session.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace smashset {

namespace {

[[nodiscard]] double compute_sine_delta(std::int32_t tick) noexcept {
    const double t1 = (2.0 * kPi * static_cast<double>(tick)) / 100.0;
    const double t0 = (2.0 * kPi * static_cast<double>(tick - 1)) / 100.0;
    return std::sin(t1) - std::sin(t0);
}

[[nodiscard]] std::int32_t key_item_pickup_delta(std::size_t key_idx) noexcept {
    if (key_idx >= 6U && key_idx <= 15U) {
        return 2;
    }
    if (key_idx == 17U) {
        return 3;  // Clean
    }
    if (key_idx == 18U) {
        return 5;  // BallBomb
    }
    return 1;
}

[[nodiscard]] const char* key_item_pickup_popup(std::size_t key_idx) noexcept {
    if (key_idx >= 6U && key_idx <= 15U) {
        return "GET! X 2";
    }
    if (key_idx == 17U) {
        return "GET! X 3";
    }
    if (key_idx == 18U) {
        return "GET! X 5";
    }
    return "GET!";
}

struct WeightedEntry {
    std::int32_t id;
    std::int32_t weight;
};

template <std::size_t N>
[[nodiscard]] std::int32_t pick_weighted(const std::array<WeightedEntry, N>& table,
                                         TrialRng& rng) noexcept {
    std::int32_t total = 0;
    for (const auto& entry : table) {
        total += entry.weight;
    }
    if (total <= 0) {
        return table[0].id;
    }
    std::int32_t roll = rng.next_int(total);
    for (const auto& entry : table) {
        if (roll < entry.weight) {
            return entry.id;
        }
        roll -= entry.weight;
    }
    return table.back().id;
}

}  // namespace

void TrialSession::spawn_hotbar_particles(std::size_t key_idx) noexcept {
    // Wait: find matching equipped slot so particles burst from that slot's icon center.
    // Callers with KeyItemSet check slot indices directly; fallback center matches slot 0.
    const double cx = 348.0 + static_cast<double>(key_idx % 4U) * 36.0;
    spawn_radial_star1_burst(upper_effects_, cx, 34.0, 36, 6.0, 8, 30);
}

void TrialSession::spawn_item_with_pattern(double x,
                                           double y,
                                           std::int32_t item_id,
                                           std::int32_t pattern,
                                           std::int32_t dir,
                                           std::int32_t hidden_flag_slot,
                                           std::vector<AudioCommand>* audio_out) {
    FallingItem item;
    item.item_id = item_id;
    item.hidden_flag_slot = hidden_flag_slot;
    item.x = x;
    item.y = y;
    item.move_pattern = (item_id >= 15) ? 0 : ((item_id == 6 && pattern == 1) ? 0 : pattern);
    item.dir = dir;
    items_.push_back(item);

    if (audio_out != nullptr) {
        audio_out->push_back(
            AudioCommand::play_sfx(item_id < 15 ? SfxId::ItemOpen : SfxId::KeyItem));
    }
}

void TrialSession::spawn_random_item(double x,
                                     double y,
                                     std::int32_t item_id,
                                     std::int32_t dir,
                                     std::vector<AudioCommand>* audio_out) {
    std::int32_t pattern = 0;
    if (rng_.next_int(2) == 0) {
        pattern = 0;
    } else if (rng_.next_int(8) == 0) {
        pattern = 1;
    } else if (rng_.next_int(3) == 0) {
        pattern = 6 + rng_.next_int(2);
    } else {
        pattern = 2 + rng_.next_int(4);
    }
    spawn_item_with_pattern(x, y, item_id, pattern, dir, -1, audio_out);
}

void TrialSession::spawn_plus_item_drop(double x, double y, std::vector<AudioCommand>& audio_out) {
    constexpr std::array<WeightedEntry, 6> kPlusWeights{{
        {0, 3},   // Barrier
        {1, 5},   // Recover1
        {2, 1},   // Recover3
        {3, 4},   // Quick
        {4, 3},   // Long
        {5, 1},   // MachineGun
    }};
    spawn_random_item(x, y, pick_weighted(kPlusWeights, rng_), 1, &audio_out);
}

void TrialSession::spawn_minus_item_burst(double x, double y, std::vector<AudioCommand>& audio_out) {
    spawn_item_with_pattern(x, y, 7, 1, 1, -1, &audio_out);                     // Damage1 (fast straight)
    spawn_item_with_pattern(x, y, 8, 0, 1, -1, &audio_out);                     // Damage3 (straight)
    spawn_item_with_pattern(x, y, 9, 2 + rng_.next_int(2), 1, -1, &audio_out);  // Slow
    spawn_item_with_pattern(x, y, 11, 4 + rng_.next_int(2), 1, -1, &audio_out); // Blind
    spawn_item_with_pattern(x, y, 13, 6 + rng_.next_int(2), 1, -1, &audio_out); // Stop
}

void TrialSession::drop_boss_reward(std::int32_t reward_id,
                                    double x,
                                    double y,
                                    const KeyItemSet& key_items,
                                    std::vector<AudioCommand>& audio_out) {
    auto spawn_key = [&](std::size_t key_idx, std::int32_t flag_slot = -1) {
        spawn_item_with_pattern(
            x, y, static_cast<std::int32_t>(15U + key_idx), 0, 1, flag_slot, &audio_out);
    };
    auto spawn_case9 = [&]() {
        constexpr std::array<WeightedEntry, 16> kPool{{
            {1, 8},   // Recover1
            {3, 5},   // Quick
            {4, 10},  // Long
            {6, 2},   // Death
            {7, 3},   // Damage1
            {8, 2},   // Damage3
            {9, 1},   // Slow
            {10, 4},  // Short
            {11, 4},  // Blind
            {12, 4},  // Switch
            {13, 4},  // Stop
            {14, 4},  // Lock
            {15, 5},  // StagePass
            {16, 1},  // Init
            {17, 3},  // Clean
            {18, 10}, // BallBomb
        }};
        std::array<WeightedEntry, 16> eligible{};
        std::size_t eligible_count = 0;
        std::int32_t total = 0;
        for (const auto& entry : kPool) {
            const auto u_idx = static_cast<std::size_t>(entry.id);
            if (key_items.owned_counts[u_idx] < kKeyItemCatalog[u_idx].max_count) {
                eligible[eligible_count++] = entry;
                total += entry.weight;
            }
        }
        if (eligible_count == 0U || total <= 0) {
            return;
        }
        std::int32_t roll = rng_.next_int(total);
        for (std::size_t i = 0; i < eligible_count; ++i) {
            if (roll < eligible[i].weight) {
                spawn_key(static_cast<std::size_t>(eligible[i].id));
                return;
            }
            roll -= eligible[i].weight;
        }
    };

    switch (reward_id) {
        case 0:  // BigEye1
            if (key_items.owned_counts[18] == 0) {
                spawn_key(18U);
            } else if (key_items.owned_counts[6] == 0) {
                spawn_key(6U);
            } else if (key_items.owned_counts[19] == 0) {
                spawn_key(19U);
            } else if (key_items.hidden_barrier_found[0] == 0) {
                spawn_key(0U, 0);
            } else if (key_items.hidden_machinegun_found[0] == 0) {
                spawn_key(5U, 0);
            } else if (rng_.next_int(2) == 0) {
                spawn_case9();
            }
            break;

        case 1:  // Ryman1
            if (key_items.owned_counts[20] == 0) {
                spawn_key(20U);
            } else if (key_items.hidden_recover3_found[0] == 0) {
                spawn_key(2U, 0);
            } else if (key_items.hidden_barrier_found[0] == 0) {
                spawn_key(0U, 0);
            } else if (key_items.hidden_machinegun_found[0] == 0) {
                spawn_key(5U, 0);
            } else if (key_items.owned_counts[23] == 0) {
                spawn_key(23U);
            } else if (key_items.owned_counts[24] == 0) {
                spawn_key(24U);
            } else if (rng_.next_int(5) == 0) {
                spawn_case9();
            }
            break;

        case 2:  // Gray1 (UFO1)
            if (key_items.owned_counts[26] == 0) {
                spawn_key(26U);
            } else {
                spawn_case9();
            }
            break;

        case 3:  // BigEye2
            if (key_items.owned_counts[25] == 0) {
                spawn_key(25U);
            } else {
                spawn_case9();
            }
            break;

        case 4:  // Ryman2
            if (key_items.hidden_machinegun_found[1] == 0) {
                spawn_key(5U, 1);
            } else {
                spawn_case9();
            }
            break;

        case 5:  // Gray2 (UFO2)
            if (key_items.owned_counts[21] == 0) {
                spawn_key(21U);
            } else {
                spawn_case9();
            }
            break;

        case 6:  // BigEye3 (SPEED St.20+)
            if (key_items.owned_counts[27] == 0) {
                spawn_key(27U);
            } else {
                spawn_case9();
            }
            break;

        case 7:  // Ryman3 (PANIC St.20+)
            if (key_items.owned_counts[28] == 0) {
                spawn_key(28U);
            } else {
                spawn_case9();
            }
            break;

        case 9:
        default:
            spawn_case9();
            break;
    }
}

void TrialSession::on_marble_broken(const Block& marble,
                                    std::int32_t col,
                                    std::int32_t row,
                                    const KeyItemSet& key_items,
                                    std::vector<AudioCommand>& audio_out) {
    if (!marble.is_gun_boss_marble) {
        return;
    }

    if (rng_.next_int(3) == 0) {
        const std::int32_t item_id = (rng_.next_int(3) == 0) ? 5 : 7;  // Damage1:2, MachineGun:1
        const std::int32_t pattern = 2 + rng_.next_int(2);
        spawn_item_with_pattern(
            col * 12.0 + 6.0, row * 12.0 + 6.0, item_id, pattern, 1, -1, &audio_out);
    }

    if (remaining_marble_count() == 0) {
        if (mode_ == SinglePlayMode::Gun && current_stage_ == 30 &&
            key_items.owned_counts[29] == 0) {
            spawn_item_with_pattern(18.0, 66.0, 15 + 29, 0, 1, -1, &audio_out);
        } else if (key_items.hidden_machinegun_found[2] == 0U) {
            spawn_item_with_pattern(18.0, 66.0, 15 + 5, 0, 1, 2, &audio_out);
        }
    }
}

void TrialSession::spawn_block_normal_drop(double x,
                                           double y,
                                           const KeyItemSet& key_items,
                                           std::vector<AudioCommand>& audio_out) {
    if (rng_.next_int(520) == 0 && key_item_drop_lockout_ == 0 &&
        active_key_item_pickup_count() == 0) {
        drop_boss_reward(9, x, y, key_items, audio_out);
        return;
    }

    const std::int32_t denom = item_drop_denom_for_stage();
    const std::int32_t max_active = max_active_items_for_stage();
    if (static_cast<std::int32_t>(items_.size()) >= max_active || rng_.next_int(denom) != 0) {
        return;
    }

    constexpr std::array<WeightedEntry, 15> kNormalDropWeights{{
        {0, 3},   // Barrier
        {1, 7},   // Recover1
        {2, 1},   // Recover3
        {3, 4},   // Quick
        {4, 3},   // Long
        {5, 1},   // MachineGun
        {6, 2},   // Death
        {7, 9},   // Damage1
        {8, 2},   // Damage3
        {9, 7},   // Slow
        {10, 9},  // Short
        {11, 7},  // Blind
        {12, 9},  // Switch
        {13, 9},  // Stop
        {14, 9},  // Lock
    }};
    constexpr std::array<WeightedEntry, 15> kGunDropWeights{{
        {0, 3},    // Barrier
        {1, 7},    // Recover1
        {2, 1},    // Recover3
        {3, 4},    // Quick
        {4, 3},    // Long
        {5, 100},  // MachineGun override (0x0042d815)
        {6, 2},    // Death
        {7, 9},    // Damage1
        {8, 2},    // Damage3
        {9, 7},    // Slow
        {10, 9},   // Short
        {11, 7},   // Blind
        {12, 9},   // Switch
        {13, 9},   // Stop
        {14, 9},   // Lock
    }};
    const std::int32_t item_id = (mode_ == SinglePlayMode::Gun)
                                     ? pick_weighted(kGunDropWeights, rng_)
                                     : pick_weighted(kNormalDropWeights, rng_);
    spawn_random_item(x, y, item_id, 1, &audio_out);
}

void TrialSession::apply_falling_item_effect(std::int32_t item_id,
                                             const Localization& localization,
                                             std::vector<AudioCommand>& audio_out) {
    const double sx = static_cast<double>(world_to_screen_x(paddle_.x + 6.0, paddle_.y));
    const double sy = static_cast<double>(world_to_screen_y(paddle_.x + 6.0, paddle_.y));

    switch (item_id) {
        case 0:
            activate_gauge(GaugeKind::Barrier);
            spawn_text_effect(upper_effects_, sx, sy, "BARRIER", 1, 0.07, rng_);
            log_localized(TextKey::LogItemBarrier, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemBarrier));
            break;
        case 1:
            add_paddle_life(1, audio_out);
            spawn_text_effect(upper_effects_, sx, sy, "+1", 1, 0.07, rng_);
            log_localized(TextKey::LogItemRecover1, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemRecover1));
            break;
        case 2:
            add_paddle_life(3, audio_out);
            spawn_text_effect(upper_effects_, sx, sy, "+3", 1, 0.07, rng_);
            log_localized(TextKey::LogItemRecover3, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemRecover3));
            break;
        case 3:
            paddle_.speed = std::clamp(paddle_.speed + 0.2, 0.2, 10.0);
            spawn_text_effect(upper_effects_, sx, sy, "SPEED UP", 1, 0.07, rng_);
            spawn_clock_effect(
                upper_effects_,
                static_cast<double>(world_to_screen_x(paddle_.x + 6.0, 66.0)),
                static_cast<double>(world_to_screen_y(paddle_.x + 6.0, 66.0)),
                1);
            log_localized(TextKey::LogItemQuick, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemQuick));
            break;
        case 4:
            paddle_.segments = std::clamp<std::int32_t>(paddle_.segments + 1, 0, 12);
            spawn_text_effect(upper_effects_, sx, sy, "LONG", 1, 0.07, rng_);
            spawn_cursor_effect(
                upper_effects_,
                static_cast<double>(world_to_screen_x(paddle_.x + 3.0, paddle_.y - 10.0)),
                static_cast<double>(world_to_screen_y(paddle_.x + 3.0, paddle_.y - 10.0)) - 10.0,
                0);
            spawn_cursor_effect(
                upper_effects_,
                static_cast<double>(world_to_screen_x(paddle_.x + 3.0, paddle_.y + 10.0)),
                static_cast<double>(world_to_screen_y(paddle_.x + 3.0, paddle_.y + 10.0)) - 10.0,
                1);
            log_localized(TextKey::LogItemLong, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemLong));
            break;
        case 5:
            activate_gauge(GaugeKind::MachineGun);
            spawn_text_effect(upper_effects_, sx, sy, "MACHINE GUN", 1, 0.07, rng_);
            log_localized(TextKey::LogItemMachineGun, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemMachineGun));
            break;
        case 6:
            add_paddle_life(-10, audio_out);
            spawn_text_effect(upper_effects_, sx, sy, "GAME OVER", 2, 0.07, rng_);
            log_localized(TextKey::LogItemDeath, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemDeath));
            break;
        case 7:
            add_paddle_life(-1, audio_out);
            spawn_text_effect(upper_effects_, sx, sy, "-1", 2, 0.07, rng_);
            log_localized(TextKey::LogItemDamage1, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemDamage1));
            break;
        case 8:
            add_paddle_life(-3, audio_out);
            spawn_text_effect(upper_effects_, sx, sy, "-3", 2, 0.07, rng_);
            log_localized(TextKey::LogItemDamage3, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemDamage3));
            break;
        case 9:
            paddle_.speed = std::clamp(paddle_.speed - 0.2, 0.2, 10.0);
            spawn_text_effect(upper_effects_, sx, sy, "SPEED DOWN", 2, 0.07, rng_);
            spawn_clock_effect(
                upper_effects_,
                static_cast<double>(world_to_screen_x(paddle_.x + 6.0, 66.0)),
                static_cast<double>(world_to_screen_y(paddle_.x + 6.0, 66.0)),
                0);
            log_localized(TextKey::LogItemSlow, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemSlow));
            break;
        case 10:
            paddle_.segments = std::clamp<std::int32_t>(paddle_.segments - 1, 0, 12);
            spawn_text_effect(upper_effects_, sx, sy, "SHORT", 2, 0.07, rng_);
            spawn_cursor_effect(
                upper_effects_,
                static_cast<double>(world_to_screen_x(paddle_.x + 3.0, paddle_.y + 50.0)),
                static_cast<double>(world_to_screen_y(paddle_.x + 3.0, paddle_.y + 50.0)) - 10.0,
                0);
            spawn_cursor_effect(
                upper_effects_,
                static_cast<double>(world_to_screen_x(paddle_.x + 3.0, paddle_.y - 50.0)),
                static_cast<double>(world_to_screen_y(paddle_.x + 3.0, paddle_.y - 50.0)) - 10.0,
                1);
            log_localized(TextKey::LogItemShort, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemShort));
            break;
        case 11:
            activate_gauge(GaugeKind::Blind);
            spawn_text_effect(upper_effects_, sx, sy, "BALLOON", 2, 0.07, rng_);
            log_localized(TextKey::LogItemBlind, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemBlind));
            break;
        case 12:
            activate_gauge(GaugeKind::Switch);
            spawn_text_effect(upper_effects_, sx, sy, "SWITCH", 2, 0.07, rng_);
            log_localized(TextKey::LogItemSwitch, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemSwitch));
            break;
        case 13:
            activate_gauge(GaugeKind::Stop);
            spawn_text_effect(upper_effects_, sx, sy, "STOP", 2, 0.07, rng_);
            log_localized(TextKey::LogItemStop, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemStop));
            break;
        case 14:
            activate_gauge(GaugeKind::Lock);
            spawn_text_effect(upper_effects_, sx, sy, "LOCK", 2, 0.07, rng_);
            log_localized(TextKey::LogItemLock, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemLock));
            break;
        default:
            break;
    }
}

void TrialSession::collect_key_item_pickup(std::int32_t key_idx,
                                           std::int32_t hidden_flag_slot,
                                           KeyItemSet& key_items,
                                           const Localization& localization,
                                           std::vector<AudioCommand>& audio_out) {
    if (key_idx < 0 || static_cast<std::size_t>(key_idx) >= kKeyItemCount) {
        return;
    }
    const auto u_idx = static_cast<std::size_t>(key_idx);
    const std::int32_t delta = key_item_pickup_delta(u_idx);
    const std::int32_t cap = kKeyItemCatalog[u_idx].max_count;
    key_items.owned_counts[u_idx] =
        std::min<std::int32_t>(cap, key_items.owned_counts[u_idx] + delta);
    // Charges only refill automatically on new game start unless previously 0? Original KeyItem
    // pickup ONLY increments owned_counts (refill runs once at game start 0x004038e7); match 1:1.

    if (hidden_flag_slot >= 0 && hidden_flag_slot < 3) {
        const auto u_flag = static_cast<std::size_t>(hidden_flag_slot);
        if (u_idx == 0U) {
            key_items.hidden_barrier_found[u_flag] = 1U;
        } else if (u_idx == 2U) {
            key_items.hidden_recover3_found[u_flag] = 1U;
        } else if (u_idx == 5U) {
            key_items.hidden_machinegun_found[u_flag] = 1U;
        }
    }

    const double sx = static_cast<double>(world_to_screen_x(paddle_.x + 6.0, paddle_.y));
    const double sy = static_cast<double>(world_to_screen_y(paddle_.x + 6.0, paddle_.y));
    spawn_text_effect(
        upper_effects_, sx, sy, key_item_pickup_popup(u_idx), 3, 0.07, rng_);
    log_localized(TextKey::LogKeyItemGet, localization, TextColor::White);
    audio_out.push_back(AudioCommand::play_sfx(SfxId::GetKeyItem));
}

void TrialSession::tick_falling_items(KeyItemSet& key_items,
                                      const Localization& localization,
                                      std::vector<AudioCommand>& audio_out) {
    auto slot_hotbar_burst = [&](std::size_t key_idx) {
        for (std::size_t slot = 0; slot < kKeyItemSlotCount; ++slot) {
            if (key_items.equipped_slots[slot] == static_cast<std::int32_t>(key_idx)) {
                const double gap = (slot >= 4U) ? 15.0 : 0.0;
                const double cx = 348.0 + gap + static_cast<double>(slot) * 36.0;
                spawn_radial_star1_burst(upper_effects_, cx, 34.0, 36, 6.0, 8, 30);
                return;
            }
        }
        spawn_hotbar_particles(key_idx);
    };

    for (std::size_t i = items_.size(); i > 0U; --i) {
        FallingItem& item = items_[i - 1U];
        if (!item.alive) {
            items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i - 1U));
            continue;
        }

        ++item.tick;
        const auto d = static_cast<double>(item.dir);
        switch (item.move_pattern) {
            case 0:
                item.vx = 1.0 * d;
                item.vy = 0.0;
                break;
            case 1:
                item.vx = 3.0 * d;
                item.vy = 0.0;
                break;
            case 2:
                item.vx = 0.9 * d;
                item.vy = 40.0 * d * compute_sine_delta(item.tick);
                break;
            case 3:
                item.vx = 0.9 * d;
                item.vy = -40.0 * d * compute_sine_delta(item.tick);
                break;
            case 4:
                item.vx = 1.3 * d;
                item.vy = 35.0 * d * compute_sine_delta(item.tick);
                break;
            case 5:
                item.vx = 1.3 * d;
                item.vy = -35.0 * d * compute_sine_delta(item.tick);
                break;
            case 6:
                item.vx = 1.8 * d;
                item.vy = 55.0 * d * compute_sine_delta(item.tick);
                break;
            case 7:
                item.vx = 1.8 * d;
                item.vy = -55.0 * d * compute_sine_delta(item.tick);
                break;
            case 8:
                item.vx = 1.3 * d;
                item.vy = static_cast<double>(rng_.next_int(3) - 1);
                break;
            case 10:
                item.vx = 0.2 * d;
                item.vy = 0.0;
                break;
            case 11:
            default:
                break;
        }

        item.x += item.vx;
        item.y += item.vy;

        if (item.is_key_item()) {
            const double px = static_cast<double>(world_to_screen_x(item.x, item.y)) +
                              static_cast<double>(rng_.next_sym(17));
            const double py = static_cast<double>(world_to_screen_y(item.x, item.y)) +
                              static_cast<double>(rng_.next_sym(17));
            const std::int32_t dur = rng_.next_int(30) + 30;
            spawn_star_particle(lower_effects_, EffectKind::Star1, px, py, 0.0, 0.0, 4, dur);
        }

        if (item.vx > 0.0 && item.x + 6.0 > 240.0 && item.x - 6.0 < 246.0) {
            if (paddle_.contains_item_y(item.y)) {
                auto reflect_along_sight = [&]() {
                    item.vx = polar_vx(paddle_.sight.angle, 6.0);
                    item.vy = polar_vy(paddle_.sight.angle, 6.0);
                    item.dir = (item.vx < 0.0) ? -1 : 1;
                    item.move_pattern = 11;
                    paddle_.sight.visible = false;
                    log_localized(TextKey::LogItemReflected, localization, TextColor::White);
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Sight));
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Reflection));
                };

                if (paddle_.sight.visible) {
                    reflect_along_sight();
                    continue;
                }

                if (item.is_negative_item() && key_items.is_equipped(22U) && rng_.next_int(3) == 0) {
                    log_localized(TextKey::LogKeyItemMiss, localization, TextColor::Cyan);
                    slot_hotbar_burst(22U);
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Miss));
                    const double sx = static_cast<double>(world_to_screen_x(item.x, item.y));
                    const double sy = static_cast<double>(world_to_screen_y(item.x, item.y));
                    spawn_radial_star1_burst(upper_effects_, sx, sy, 13, 10.0, 0, 12);
                    spawn_text_effect(upper_effects_, sx, sy, "MISS", 3, 0.07, rng_);
                    items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i - 1U));
                    continue;
                }

                if (item.is_negative_item()) {
                    const auto shield_idx = static_cast<std::size_t>(item.item_id);
                    if (shield_idx < kKeyItemCount && key_items.is_equipped(shield_idx) &&
                        remaining_charges_[shield_idx] > 0) {
                        if (!infinite_items_) {
                            --remaining_charges_[shield_idx];
                        }
                        const auto shield_log = static_cast<TextKey>(
                            static_cast<std::uint16_t>(TextKey::LogKeyReflectDeath) +
                            static_cast<std::uint16_t>(item.item_id - 6));
                        log_localized(shield_log, localization, TextColor::Cyan);
                        slot_hotbar_burst(shield_idx);
                        audio_out.push_back(AudioCommand::play_sfx(SfxId::KeyItemReflection));
                        reflect_along_sight();
                        continue;
                    }
                }

                if (item.is_key_item()) {
                    collect_key_item_pickup(
                        item.item_id - 15, item.hidden_flag_slot, key_items, localization, audio_out);
                } else {
                    apply_falling_item_effect(item.item_id, localization, audio_out);
                }
                items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i - 1U));
                continue;
            }

            if (item.y + 6.0 > 12.0 && item.y - 6.0 < 120.0 &&
                paddle_.is_gauge_active(GaugeKind::Barrier)) {
                item.vx = -6.0;
                item.vy = 0.0;
                item.dir = -1;
                item.move_pattern = 11;
                log_localized(TextKey::LogItemReflected, localization, TextColor::White);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Barrier));
                continue;
            }
        }

        if (item.x < -100.0 || item.x > 352.0 || item.y < -200.0 || item.y > 332.0) {
            items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i - 1U));
        }
    }
}

void TrialSession::tick_hotbar_keys(const KeyStateTracker& keys,
                                    KeyItemSet& key_items,
                                    const Localization& localization,
                                    std::vector<AudioCommand>& audio_out) {
    if (phase_ != TrialPhase::Playing) {
        return;
    }

    constexpr std::array<std::uint8_t, kKeyItemSlotCount> kSlotKeys{{
        dik::k1,
        dik::k2,
        dik::k3,
        dik::k4,
        dik::k5,
        dik::k6,
        dik::k7,
        dik::k8,
    }};

    for (std::size_t slot = 0; slot < kKeyItemSlotCount; ++slot) {
        if (!keys.just_pressed(kSlotKeys[slot])) {
            continue;
        }
        const std::int32_t item_idx = key_items.equipped_slots[slot];
        if (item_idx < 0 || static_cast<std::size_t>(item_idx) >= kKeyItemCount) {
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Baw));
            continue;
        }
        const auto u_idx = static_cast<std::size_t>(item_idx);
        const auto& meta = kKeyItemCatalog[u_idx];
        const bool passive_without_active = meta.is_passive && (u_idx != 18U);
        if (passive_without_active || remaining_charges_[u_idx] <= 0) {
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Baw));
            continue;
        }
        if (u_idx == 15U && (current_stage_ % 10 == 0)) {
            log_localized(TextKey::LogKeyStagePassFail, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Baw));
            continue;
        }

        if (!infinite_items_) {
            --remaining_charges_[u_idx];
        }
        const double gap = (slot >= 4U) ? 15.0 : 0.0;
        const double cx = 348.0 + gap + static_cast<double>(slot) * 36.0;
        spawn_radial_star1_burst(upper_effects_, cx, 34.0, 36, 6.0, 8, 30);

        switch (u_idx) {
            case 0U:  // Barrier
                apply_falling_item_effect(0, localization, audio_out);
                break;
            case 1U:  // Recover1
                add_paddle_life(1, audio_out);
                log_localized(TextKey::LogKeyRecover1, localization, TextColor::Cyan);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemRecover1));
                break;
            case 2U:  // Recover3
                add_paddle_life(3, audio_out);
                log_localized(TextKey::LogKeyRecover3, localization, TextColor::Cyan);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemRecover3));
                break;
            case 3U:  // Quick
                paddle_.speed = std::clamp(paddle_.speed + 0.2, 0.2, 10.0);
                log_localized(TextKey::LogKeyQuick, localization, TextColor::Cyan);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemQuick));
                break;
            case 4U:  // Long
                paddle_.segments = std::clamp<std::int32_t>(paddle_.segments + 1, 0, 12);
                log_localized(TextKey::LogKeyLong, localization, TextColor::Cyan);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemLong));
                break;
            case 5U:  // MachineGun
                activate_gauge(GaugeKind::MachineGun);
                log_localized(TextKey::LogKeyMachineGun, localization, TextColor::Cyan);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemMachineGun));
                break;
            case 15U:  // StagePass
                for (std::int32_t c = 0; c < kFieldCols; ++c) {
                    for (std::int32_t r = 1; r < kFieldRows - 1; ++r) {
                        auto& st = grid_[static_cast<std::size_t>(c)][static_cast<std::size_t>(r)].stack;
                        for (Block& b : st) {
                            if (b.kind == BlockKind::Marble) {
                                b.alive = false;
                            }
                        }
                        st.erase(std::remove_if(st.begin(),
                                                st.end(),
                                                [](const Block& b) { return !b.alive; }),
                                 st.end());
                    }
                }
                remove_effects_by_kind(upper_effects_, EffectKind::ReadyGo);
                key_item_drop_lockout_ = 2;
                log_localized(TextKey::LogKeyStagePass, localization, TextColor::Cyan);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::KeyItemPass));
                break;
            case 16U:  // Init
                paddle_.segments = 6;
                paddle_.life = 5;
                paddle_.speed = 0.7;
                {
                    const double half = paddle_.half_length();
                    paddle_.y = std::clamp(paddle_.y, 12.0 + half, 120.0 - half);
                }
                log_localized(TextKey::LogKeyInit, localization, TextColor::Cyan);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::KeyItemInit));
                break;
            case 17U:  // Clean
                for (auto& g : paddle_.gauges) {
                    g.remaining = 0;
                }
                paddle_.active_gauge_order.clear();
                log_localized(TextKey::LogKeyClean, localization, TextColor::Cyan);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::KeyItemClean));
                break;
            case 18U:  // BallBomb
                log_localized(TextKey::LogKeyBallBomb, localization, TextColor::Cyan);
                for (const Ball& ball : balls_) {
                    if (!ball.alive) {
                        continue;
                    }
                    const std::int32_t gc =
                        std::clamp<std::int32_t>(static_cast<std::int32_t>(ball.x) / 12, 0, kFieldCols - 1);
                    const std::int32_t gr =
                        std::clamp<std::int32_t>(static_cast<std::int32_t>(ball.y) / 12, 0, kFieldRows - 1);
                    explode_at(gc, gr, key_items, localization, audio_out);
                }
                // Original plays Bomb1 once after detonating around every ball (0x00410657).
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Bomb1));
                break;
            default:
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Baw));
                break;
        }
    }
}

void TrialSession::check_hidden_milestones(const KeyItemSet& key_items,
                                           std::int32_t active_pickups,
                                           const Localization& localization,
                                           std::vector<AudioCommand>& audio_out) {
    if (!milestone_1m_triggered_ && score_ >= 1000000 && key_items.hidden_recover3_found[2] == 0U &&
        active_pickups == 0) {
        milestone_1m_triggered_ = true;
        log_localized(TextKey::LogScore1M, localization, TextColor::Yellow);
        log_localized(TextKey::LogKeyItemSpawned, localization, TextColor::Yellow);
        spawn_item_with_pattern(18.0, 66.0, 15 + 2, 0, 1, 2, &audio_out);
        ++active_pickups;
    }
    if (!milestone_500k_triggered_ && score_ >= 500000 && key_items.hidden_barrier_found[2] == 0U &&
        active_pickups == 0) {
        milestone_500k_triggered_ = true;
        log_localized(TextKey::LogScore500k, localization, TextColor::Yellow);
        log_localized(TextKey::LogKeyItemSpawned, localization, TextColor::Yellow);
        spawn_item_with_pattern(18.0, 66.0, 15 + 0, 0, 1, 2, &audio_out);
        ++active_pickups;
    }

    if (stage_had_goki_ && !goki_all_clear_triggered_ && key_items.hidden_recover3_found[1] == 0U &&
        remaining_goki_block_count() == 0) {
        std::int32_t goki_entities = 0;
        for (const EnemyEntity& e : enemies_) {
            if (e.alive && e.kind == EnemyKind::Goki) {
                ++goki_entities;
            }
        }
        if (goki_entities == 0 && active_pickups == 0) {
            goki_all_clear_triggered_ = true;
            log_localized(TextKey::LogGokiAllClear, localization, TextColor::Yellow);
            log_localized(TextKey::LogKeyItemSpawned, localization, TextColor::Yellow);
            spawn_item_with_pattern(18.0, 66.0, 15 + 2, 0, 1, 1, &audio_out);
        }
    }
}

}  // namespace smashset
