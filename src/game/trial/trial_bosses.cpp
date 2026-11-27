#include "game/trial/trial_session.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace smashset {

namespace {

void regulate_enemy_speed(EnemyEntity& e) noexcept {
    if (e.target_speed <= 0.0) {
        return;
    }
    const double spd = std::hypot(e.vx, e.vy);
    if (spd == 0.0) {
        return;
    }
    if (spd < e.target_speed) {
        e.vx *= 1.05;
        e.vy *= 1.05;
    } else if (spd > e.target_speed) {
        e.vx *= 0.98;
        e.vy *= 0.98;
    }
}

}  // namespace

void TrialSession::on_enemy_defeated(EnemyEntity& enemy,
                                     const KeyItemSet& key_items,
                                     const Localization& localization,
                                     std::vector<AudioCommand>& audio_out) {
    enemy.alive = false;
    const EnemyKind kind = enemy.kind;
    const double ex = enemy.x;
    const double ey = enemy.y;
    const std::int32_t reward_id = enemy.reward_id;

    const double sx = static_cast<double>(world_to_screen_x(ex, ey));
    const double sy = static_cast<double>(world_to_screen_y(ex, ey));

    if (kind == EnemyKind::SmallEye) {
        for (std::int32_t i = 0; i < 20; ++i) {
            const double ang = (2.0 * kPi * static_cast<double>(i)) / 20.0;
            spawn_star_particle(upper_effects_,
                                EffectKind::Star2,
                                sx,
                                sy,
                                std::cos(ang) * 10.0,
                                -std::sin(ang) * 10.0,
                                1,
                                20);
        }
        return;
    }

    if (kind == EnemyKind::Goki) {
        add_score(100);
        return;
    }

    if (kind == EnemyKind::Ryman4) {
        add_score(2000);
        spawn_text_effect(upper_effects_, sx, sy, "GOOD JOB!", 2, 0.07, rng_);
        return;
    }

    // CBossBase death burst: 24 radial Effect_Spark (speed 20, color 1, dur 25).
    spawn_radial_spark_burst(upper_effects_, sx, sy, 24, 20.0, 1, 25);

    switch (kind) {
        case EnemyKind::BigEye1:
        case EnemyKind::BigEye2:
            add_score(10000);
            drop_boss_reward(reward_id, ex, ey, key_items, audio_out);
            break;
        case EnemyKind::BigEye3:
        case EnemyKind::BigEye4:
            add_score(enemy.killed_by_bomb ? 10000 : 30000);
            drop_boss_reward(reward_id, ex, ey, key_items, audio_out);
            break;
        case EnemyKind::Ryman1:
        case EnemyKind::Ryman2:
        case EnemyKind::Ryman3:
            add_score(20000);
            drop_boss_reward(reward_id, ex, ey, key_items, audio_out);
            break;
        case EnemyKind::UFO1:
            add_score(30000);
            for (int k = 0; k < 3; ++k) {
                enemies_.push_back(make_enemy(EnemyKind::Gray1, ex, ey, rng_));
            }
            break;
        case EnemyKind::UFO2:
            add_score(50000);
            for (int k = 0; k < 3; ++k) {
                enemies_.push_back(make_enemy(EnemyKind::Gray2, ex, ey, rng_));
            }
            break;
        case EnemyKind::Gray1:
        case EnemyKind::Gray2:
            add_score(5000);
            if (remaining_boss_count() == 0) {
                drop_boss_reward(reward_id, ex, ey, key_items, audio_out);
                bool no_equipped = true;
                for (const std::int32_t slot_val : key_items.equipped_slots) {
                    if (slot_val >= 0) {
                        no_equipped = false;
                        break;
                    }
                }
                if (no_equipped && key_items.hidden_barrier_found[1] == 0U) {
                    log_localized(TextKey::LogUfoNoKeyItem, localization, TextColor::Yellow);
                    log_localized(TextKey::LogKeyItemSpawned, localization, TextColor::Yellow);
                    spawn_item_with_pattern(18.0, 66.0, 15 + 0, 0, 1, 1, &audio_out);
                }
            }
            break;
        default:
            break;
    }
}

void TrialSession::on_enemy_hit_by_ball(EnemyEntity& enemy,
                                        Ball& ball,
                                        const Localization& localization,
                                        std::vector<AudioCommand>& audio_out) {
    const double sx = static_cast<double>(world_to_screen_x(enemy.x, enemy.y));
    const double sy = static_cast<double>(world_to_screen_y(enemy.x, enemy.y));
    const bool smash = ball.is_smash();

    auto spawn_boss_hit = [&]() {
        for (int s = 0; s < 5; ++s) {
            spawn_star3_particle(upper_effects_, sx, sy, 8, 0.18, rng_);
        }
        for (int s = 0; s < 24; ++s) {
            const double ang = (2.0 * kPi * static_cast<double>(s)) / 24.0;
            spawn_star_particle(upper_effects_,
                                EffectKind::Star2,
                                sx,
                                sy,
                                std::cos(ang) * 13.0,
                                -std::sin(ang) * 13.0,
                                8,
                                25);
        }
    };

    switch (enemy.kind) {
        case EnemyKind::UFO1:
        case EnemyKind::UFO2:
            if (smash) {
                cancel_ball_smash(ball);
            }
            spawn_text_effect(upper_effects_, sx, sy, "0", 4, 0.07, rng_);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit4));
            break;

        case EnemyKind::SmallEye:
            enemy.hp = 0;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            break;

        case EnemyKind::Goki:
            enemy.hp = 0;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Break2));
            break;

        case EnemyKind::Ryman4:
            if (smash) {
                if (ryman4_wait_state_) {
                    ryman4_wait_state_ = false;
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Poko));
                } else {
                    ryman4_wait_state_ = true;
                    cancel_ball_smash(ball);
                    enemy.hp = 0;
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
                }
            }
            break;

        case EnemyKind::Ryman1:
        case EnemyKind::Ryman2:
        case EnemyKind::Ryman3:
        case EnemyKind::Gray1:
        case EnemyKind::Gray2:
            if (!smash) {
                return;
            }
            cancel_ball_smash(ball);
            enemy.hp -= 3;
            spawn_text_effect(upper_effects_, sx, sy, "-3", 2, 0.07, rng_);
            spawn_boss_hit();
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            break;

        case EnemyKind::BigEye1:
        case EnemyKind::BigEye2:
        case EnemyKind::BigEye3:
        case EnemyKind::BigEye4:
        default: {
            const std::int32_t dmg = smash ? 3 : 1;
            if (smash) {
                cancel_ball_smash(ball);
            }
            enemy.hp -= dmg;
            spawn_text_effect(
                upper_effects_, sx, sy, smash ? "-3" : "-1", 2, 0.07, rng_);
            spawn_boss_hit();
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            break;
        }
    }
    (void)localization;
}

void TrialSession::on_enemy_hit_by_bullet(EnemyEntity& enemy,
                                          const Localization& localization,
                                          std::vector<AudioCommand>& audio_out) {
    const double sx = static_cast<double>(world_to_screen_x(enemy.x, enemy.y));
    const double sy = static_cast<double>(world_to_screen_y(enemy.x, enemy.y));

    auto spawn_boss_hit = [&]() {
        for (int s = 0; s < 5; ++s) {
            spawn_star3_particle(upper_effects_, sx, sy, 8, 0.18, rng_);
        }
        for (int s = 0; s < 24; ++s) {
            const double ang = (2.0 * kPi * static_cast<double>(s)) / 24.0;
            spawn_star_particle(upper_effects_,
                                EffectKind::Star2,
                                sx,
                                sy,
                                std::cos(ang) * 13.0,
                                -std::sin(ang) * 13.0,
                                8,
                                25);
        }
    };

    switch (enemy.kind) {
        case EnemyKind::UFO1:
        case EnemyKind::UFO2:
            spawn_text_effect(upper_effects_, sx, sy, "0", 4, 0.07, rng_);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit4));
            break;

        case EnemyKind::BigEye3:
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit3));
            break;

        case EnemyKind::BigEye1:
        case EnemyKind::BigEye2:
        case EnemyKind::BigEye4:
            enemy.hp -= 1;
            spawn_text_effect(upper_effects_, sx, sy, "-1", 2, 0.07, rng_);
            spawn_boss_hit();
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            break;

        case EnemyKind::SmallEye:
            enemy.hp = 0;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            break;

        case EnemyKind::Goki:
            enemy.hp = 0;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Break2));
            break;

        case EnemyKind::Ryman1:
        case EnemyKind::Ryman2:
        case EnemyKind::Ryman3: {
            // MachineGun counter-attack! Immediately throws 1 of {Short, Switch, Stop, Lock}.
            constexpr std::array<std::int32_t, 4> kCounterItems{10, 12, 13, 14};
            const std::int32_t cid = kCounterItems[static_cast<std::size_t>(rng_.next_int(4))];
            spawn_item_with_pattern(enemy.x, enemy.y, cid, rng_.next_int(8), 1, -1, &audio_out);
            break;
        }

        case EnemyKind::Ryman4:
            if (ryman4_wait_state_) {
                ryman4_wait_state_ = false;
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Poko));
            } else {
                ryman4_wait_state_ = true;
                enemy.hp = 0;
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            }
            break;

        case EnemyKind::Gray1:
        case EnemyKind::Gray2:
            if (rng_.next_int(3) == 0) {
                enemy.hp -= 1;
                spawn_text_effect(upper_effects_, sx, sy, "-1", 2, 0.07, rng_);
                spawn_boss_hit();
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            } else {
                spawn_radial_star1_burst(upper_effects_, sx, sy, 13, 10.0, 0, 12);
                spawn_text_effect(upper_effects_, sx, sy, "MISS", 3, 0.07, rng_);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Miss));
            }
            break;
    }
    (void)localization;
}

void TrialSession::on_enemy_bombed(EnemyEntity& enemy,
                                   const Localization& localization,
                                   std::vector<AudioCommand>& audio_out) {
    if (!enemy.alive) {
        return;
    }
    const double sx = static_cast<double>(world_to_screen_x(enemy.x, enemy.y));
    const double sy = static_cast<double>(world_to_screen_y(enemy.x, enemy.y));

    auto spawn_boss_hit = [&]() {
        for (int s = 0; s < 5; ++s) {
            spawn_star3_particle(upper_effects_, sx, sy, 8, 0.18, rng_);
        }
        for (int s = 0; s < 24; ++s) {
            const double ang = (2.0 * kPi * static_cast<double>(s)) / 24.0;
            spawn_star_particle(upper_effects_,
                                EffectKind::Star2,
                                sx,
                                sy,
                                std::cos(ang) * 13.0,
                                -std::sin(ang) * 13.0,
                                8,
                                25);
        }
    };

    switch (enemy.kind) {
        case EnemyKind::UFO1:
        case EnemyKind::UFO2:
            spawn_text_effect(upper_effects_, sx, sy, "0", 4, 0.07, rng_);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit4));
            break;

        case EnemyKind::BigEye1:
        case EnemyKind::BigEye2:
        case EnemyKind::BigEye3:
        case EnemyKind::BigEye4: {
            enemy.hp -= 1;
            spawn_text_effect(upper_effects_, sx, sy, "-1", 2, 0.07, rng_);
            spawn_boss_hit();
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            if (enemy.hp > 0) {
                const double ex = enemy.x;
                const double ey = enemy.y;
                for (int s = 0; s < 10; ++s) {
                    enemies_.push_back(make_enemy(EnemyKind::SmallEye, ex, ey, rng_));
                }
            } else {
                enemy.killed_by_bomb = true;
            }
            break;
        }

        case EnemyKind::Ryman1:
        case EnemyKind::Ryman2:
            enemy.hp -= 2;
            spawn_text_effect(upper_effects_, sx, sy, "-2", 2, 0.07, rng_);
            spawn_boss_hit();
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            if (enemy.hp <= 0) {
                enemy.killed_by_bomb = true;
            }
            break;

        case EnemyKind::Ryman3:
        case EnemyKind::Gray1:
        case EnemyKind::Gray2:
            enemy.hp -= 1;
            spawn_text_effect(upper_effects_, sx, sy, "-1", 2, 0.07, rng_);
            spawn_boss_hit();
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            if (enemy.hp <= 0) {
                enemy.killed_by_bomb = true;
            }
            break;

        case EnemyKind::Ryman4:
            ryman4_wait_state_ = false;
            break;

        case EnemyKind::SmallEye:
            enemy.hp = 0;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            break;

        case EnemyKind::Goki:
            enemy.hp = 0;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Break2));
            break;
    }
    (void)localization;
}

void TrialSession::tick_enemies(const KeyItemSet& key_items,
                                const Localization& localization,
                                std::vector<AudioCommand>& audio_out) {
    const std::int32_t boss_count_snapshot = remaining_boss_count();
    const std::size_t initial_count = enemies_.size();
    std::vector<EnemyEntity> pending_spawns;

    for (std::size_t idx = 0; idx < initial_count; ++idx) {
        EnemyEntity& e = enemies_[idx];
        if (!e.alive) {
            continue;
        }
        e.prev_x = e.x;
        e.prev_y = e.y;
        ++e.anim_tick;

        switch (e.kind) {
            case EnemyKind::BigEye1:
            case EnemyKind::BigEye2:
            case EnemyKind::BigEye3:
            case EnemyKind::BigEye4: {
                ++e.timer;
                const double sign = (e.kind == EnemyKind::BigEye1) ? 1.0 : -1.0;
                const double ang = sign * (2.0 * kPi * static_cast<double>(e.timer)) / 260.0;
                const double tx = 66.0 + 30.0 * std::sin(ang);
                const double ty = 66.0 + 30.0 * std::cos(ang);
                e.vx = (199.0 * e.vx + (tx - e.x)) / 200.0;
                e.vy = (199.0 * e.vy + (ty - e.y)) / 200.0;
                e.x += e.vx;
                e.y += e.vy;
                regulate_enemy_speed(e);

                if (paddle_.serve_timer <= 0) {
                    if (e.kind == EnemyKind::BigEye1) {
                        std::int32_t small_eyes = static_cast<std::int32_t>(pending_spawns.size());
                        for (const EnemyEntity& other : enemies_) {
                            if (other.alive && other.kind == EnemyKind::SmallEye) {
                                ++small_eyes;
                            }
                        }
                        if ((e.timer % 700) == 0 && small_eyes < 2) {
                            pending_spawns.push_back(
                                make_enemy(EnemyKind::SmallEye, e.x, e.y, rng_));
                        }
                    } else {
                        const std::int32_t spawn_int =
                            (e.kind == EnemyKind::BigEye2)
                                ? 300
                                : (e.kind == EnemyKind::BigEye3 ? 150 : 20);
                        if ((e.timer % spawn_int) == 0 &&
                            (total_movable_count() +
                             static_cast<std::int32_t>(pending_spawns.size())) < 70) {
                            pending_spawns.push_back(
                                make_enemy(EnemyKind::SmallEye, e.x, e.y, rng_));
                        }
                    }
                }
                break;
            }

            case EnemyKind::SmallEye:
                ++e.timer;
                e.x += e.vx;
                e.y += e.vy;
                regulate_enemy_speed(e);
                break;

            case EnemyKind::Ryman1:
            case EnemyKind::Ryman2:
            case EnemyKind::Ryman3: {
                e.vx = 0.0;
                e.vy = 0.0;
                e.timer = (e.timer + 1) % e.period;
                if (e.timer == 0) {
                    std::int32_t item_id = 7;
                    if (e.kind == EnemyKind::Ryman2) {
                        const std::int32_t r = rng_.next_int(5);
                        item_id = (r == 0) ? 7 : ((r == 1) ? 8 : 5);
                    } else {
                        const std::int32_t r = rng_.next_int(37);
                        if (r < 1) {
                            item_id = 1;
                        } else if (r < 10) {
                            item_id = 7;
                        } else if (r < 19) {
                            item_id = 10;
                        } else if (r < 28) {
                            item_id = 12;
                        } else {
                            item_id = 13;
                        }
                    }
                    spawn_item_with_pattern(
                        e.x, e.y, item_id, rng_.next_int(8), 1, -1, &audio_out);
                }
                break;
            }

            case EnemyKind::Ryman4:
                if (ryman4_wait_state_) {
                    e.vx *= 0.95;
                    e.vy *= 0.95;
                }
                e.x += e.vx;
                e.y += e.vy;
                if (e.x >= 120.0 && e.vx >= 0.0) {
                    e.vx = -e.vx;
                }
                break;

            case EnemyKind::UFO1:
            case EnemyKind::UFO2: {
                ++e.timer;
                e.vx = 0.0;
                e.vy = 0.0;
                const std::int32_t phase = e.timer % e.period;
                if (phase == 0 || phase == 10 || phase == 20) {
                    spawn_item_with_pattern(e.x, e.y, 10, e.burst_traj, 1, -1, &audio_out);
                    if (phase == 20) {
                        e.burst_traj = rng_.next_int(4) + 2;
                    }
                }
                const std::int32_t bonus_phase = (e.kind == EnemyKind::UFO1) ? 140 : 110;
                if (phase == bonus_phase) {
                    spawn_item_with_pattern(
                        e.x, e.y, 8, rng_.next_int(4) + 2, 1, -1, &audio_out);
                }

                // Reflected item hit detection (0x0043d8b0).
                const double hit_sq = (e.radius + 6.0) * (e.radius + 6.0);
                for (FallingItem& item : items_) {
                    if (!item.alive || item.vx >= 0.0) {
                        continue;
                    }
                    const double dx = e.x - item.x;
                    const double dy = e.y - item.y;
                    if (dx * dx + dy * dy <= hit_sq) {
                        item.alive = false;
                        e.hp -= 1;
                        const double sx = static_cast<double>(world_to_screen_x(e.x, e.y));
                        const double sy = static_cast<double>(world_to_screen_y(e.x, e.y));
                        spawn_text_effect(upper_effects_, sx, sy, "-1", 2, 0.07, rng_);
                        for (int s = 0; s < 5; ++s) {
                            spawn_star3_particle(upper_effects_, sx, sy, 8, 0.18, rng_);
                        }
                        for (int s = 0; s < 24; ++s) {
                            const double ang = (2.0 * kPi * static_cast<double>(s)) / 24.0;
                            spawn_star_particle(upper_effects_,
                                                EffectKind::Star2,
                                                sx,
                                                sy,
                                                std::cos(ang) * 13.0,
                                                -std::sin(ang) * 13.0,
                                                8,
                                                25);
                        }
                        audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
                        break;
                    }
                }
                break;
            }

            case EnemyKind::Gray1:
            case EnemyKind::Gray2: {
                ++e.timer;
                if (boss_count_snapshot != e.last_boss_count) {
                    e.last_boss_count = boss_count_snapshot;
                    e.hp += (e.kind == EnemyKind::Gray1) ? 3 : 5;
                }
                std::int32_t item_id = 7;
                if (boss_count_snapshot >= 3) {
                    e.period = (e.kind == EnemyKind::Gray1) ? 320 : 270;
                    item_id = (e.kind == EnemyKind::Gray1) ? 9 : 8;
                } else if (boss_count_snapshot == 2) {
                    e.period = (e.kind == EnemyKind::Gray1) ? 200 : 140;
                    item_id = 12;
                } else {
                    e.period = (e.kind == EnemyKind::Gray1) ? 100 : 30;
                    item_id = 7;
                }
                if (e.period > 0 && (e.timer % e.period) == 0) {
                    spawn_item_with_pattern(
                        e.x, e.y, item_id, rng_.next_int(6), 1, -1, &audio_out);
                }

                e.x += e.vx;
                e.y += e.vy;
                if (e.x >= 126.0 && e.vx >= 0.0) {
                    e.vx = -e.vx;
                }
                regulate_enemy_speed(e);
                break;
            }

            case EnemyKind::Goki: {
                if (rng_.next_int(100) == 0 && std::hypot(e.vx, e.vy) < e.target_speed + 0.1) {
                    const double rot = static_cast<double>(rng_.next_sym(1570)) / 100.0;
                    const double cs = std::cos(rot);
                    const double sn = std::sin(rot);
                    const double nvx = e.vx * cs - e.vy * sn;
                    const double nvy = e.vx * sn + e.vy * cs;
                    e.vx = nvx;
                    e.vy = nvy;
                }
                e.x += e.vx;
                e.y += e.vy;
                if (e.x >= 216.0 && e.vx >= 0.0) {
                    e.vx = -e.vx;
                }
                regulate_enemy_speed(e);
                break;
            }
        }

        // Keep enemies inside perimeter walls [12 + r, 240 - r] x [12 + r, 120 - r] + Slider P1 check.
        const double r = e.radius;
        if (e.x > kP1BarX - r && e.vx > 0.0) {
            e.x = kP1BarX - r;
            e.vx = -e.vx;
            if (e.kind == EnemyKind::SmallEye) {
                if (paddle_.contains_ball_y(e.y)) {
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit1));
                } else if (paddle_.is_gauge_active(GaugeKind::Barrier)) {
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Barrier));
                } else {
                    add_paddle_life(-1, audio_out);
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
                }
                e.vx *= 1.1;
            } else if (e.kind == EnemyKind::UFO1 || e.kind == EnemyKind::UFO2) {
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit4));
            } else if (e.kind == EnemyKind::Gray1 || e.kind == EnemyKind::Gray2) {
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit3));
            }
        }
        if (e.x < 12.0 + r && e.vx < 0.0) {
            e.x = 12.0 + r;
            e.vx = -e.vx;
        }
        if (e.y < 12.0 + r && e.vy < 0.0) {
            e.y = 12.0 + r;
            e.vy = -e.vy;
        }
        if (e.y > 120.0 - r && e.vy > 0.0) {
            e.y = 120.0 - r;
            e.vy = -e.vy;
        }

        if (e.hp <= 0 || !e.alive) {
            on_enemy_defeated(e, key_items, localization, audio_out);
        }
    }

    for (EnemyEntity& spawned : pending_spawns) {
        enemies_.push_back(spawned);
    }

    // Prune defeated enemies after loop so Gray1/2 spawning inside on_enemy_defeated is preserved.
    enemies_.erase(std::remove_if(enemies_.begin(),
                                  enemies_.end(),
                                  [](const EnemyEntity& e) { return !e.alive; }),
                   enemies_.end());
}

void TrialSession::resolve_enemy_sphere_hits(const KeyItemSet& key_items,
                                             const Localization& localization,
                                             std::vector<AudioCommand>& audio_out) {
    auto collide_spheres = [](double x1,
                              double y1,
                              double& vx1,
                              double& vy1,
                              double m1,
                              double r1,
                              double x2,
                              double y2,
                              double& vx2,
                              double& vy2,
                              double m2,
                              double r2) -> bool {
        const double dx = x2 - x1;
        const double dy = y2 - y1;
        const double min_dist = r1 + r2;
        const double dist_sq = dx * dx + dy * dy;
        if (dist_sq >= min_dist * min_dist || dist_sq <= 1e-12) {
            return false;
        }
        const double dist = std::sqrt(dist_sq);
        const double nx = dx / dist;
        const double ny = dy / dist;
        const double vn1 = vx1 * nx + vy1 * ny;
        const double vn2 = vx2 * nx + vy2 * ny;
        if (vn1 <= vn2) {
            return false;
        }
        constexpr double kRestitution = 0.8;
        const double inv_mass_sum = 1.0 / (m1 + m2);
        const double new_vn1 =
            ((1.0 + kRestitution) * m2 * vn2 + (m1 - kRestitution * m2) * vn1) * inv_mass_sum;
        const double new_vn2 =
            ((1.0 + kRestitution) * m1 * vn1 + (m2 - kRestitution * m1) * vn2) * inv_mass_sum;
        vx1 += (new_vn1 - vn1) * nx;
        vy1 += (new_vn1 - vn1) * ny;
        vx2 += (new_vn2 - vn2) * nx;
        vy2 += (new_vn2 - vn2) * ny;
        return true;
    };

    // Ball vs Ball
    for (std::size_t i = 0; i < balls_.size(); ++i) {
        if (!balls_[i].alive) {
            continue;
        }
        for (std::size_t j = i + 1U; j < balls_.size(); ++j) {
            if (!balls_[j].alive) {
                continue;
            }
            if (collide_spheres(balls_[i].x,
                                balls_[i].y,
                                balls_[i].vx,
                                balls_[i].vy,
                                balls_[i].mass,
                                balls_[i].radius,
                                balls_[j].x,
                                balls_[j].y,
                                balls_[j].vx,
                                balls_[j].vy,
                                balls_[j].mass,
                                balls_[j].radius)) {
                balls_[i].endless_timer = 0;
                balls_[j].endless_timer = 0;
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit1));
            }
        }
    }

    // Ball vs Enemy (index-based because defeating UFO/BigEye appends to enemies_).
    const std::size_t initial_enemy_count_ball = enemies_.size();
    for (Ball& ball : balls_) {
        if (!ball.alive) {
            continue;
        }
        for (std::size_t ei = 0; ei < initial_enemy_count_ball; ++ei) {
            EnemyEntity& enemy = enemies_[ei];
            if (!enemy.alive) {
                continue;
            }
            if (collide_spheres(ball.x,
                                ball.y,
                                ball.vx,
                                ball.vy,
                                ball.mass,
                                ball.radius,
                                enemy.x,
                                enemy.y,
                                enemy.vx,
                                enemy.vy,
                                enemy.mass,
                                enemy.radius)) {
                ball.endless_timer = 0;
                const bool smash_kept = (enemy.kind == EnemyKind::Goki);
                on_enemy_hit_by_ball(enemy, ball, localization, audio_out);
                if (!smash_kept) {
                    cancel_ball_smash(ball);
                }
                if (enemy.hp <= 0 && enemy.alive) {
                    on_enemy_defeated(enemy, key_items, localization, audio_out);
                }
            }
        }
    }

    // Bullet vs Enemy
    const std::size_t initial_enemy_count_bullet = enemies_.size();
    for (Bullet& bullet : bullets_) {
        if (!bullet.alive) {
            continue;
        }
        for (std::size_t ei = 0; ei < initial_enemy_count_bullet; ++ei) {
            EnemyEntity& enemy = enemies_[ei];
            if (!enemy.alive) {
                continue;
            }
            if (collide_spheres(bullet.x,
                                bullet.y,
                                bullet.vx,
                                bullet.vy,
                                bullet.mass,
                                bullet.radius,
                                enemy.x,
                                enemy.y,
                                enemy.vx,
                                enemy.vy,
                                enemy.mass,
                                enemy.radius)) {
                bullet.alive = false;
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Bullet));
                on_enemy_hit_by_bullet(enemy, localization, audio_out);
                if (enemy.hp <= 0 && enemy.alive) {
                    on_enemy_defeated(enemy, key_items, localization, audio_out);
                }
                break;
            }
        }
    }

    enemies_.erase(std::remove_if(enemies_.begin(),
                                  enemies_.end(),
                                  [](const EnemyEntity& e) { return !e.alive; }),
                   enemies_.end());
}

}  // namespace smashset
