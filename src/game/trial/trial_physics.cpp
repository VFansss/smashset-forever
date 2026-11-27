#include "game/trial/trial_session.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace smashset {

namespace {

enum HitFace : std::int32_t {
    kFaceTop = 0,
    kFaceBottom = 1,
    kFaceLeft = 2,
    kFaceRight = 3,
};

void reflect_velocity(double& vx, double& vy, std::int32_t face) noexcept {
    if (face == kFaceTop || face == kFaceBottom) {
        vy = -vy;
    } else {
        vx = -vx;
    }
}

[[nodiscard]] double support_hop_vz(BlockKind kind) noexcept {
    switch (kind) {
        case BlockKind::PlusItem:
        case BlockKind::MinusItem:
        case BlockKind::Goki:
        case BlockKind::ItemBox:
            return 8.0;
        default:
            return 15.0;
    }
}

void prune_dead_blocks(FieldTile& tile) noexcept {
    bool removed_any = false;
    for (std::size_t i = tile.stack.size(); i > 0U; --i) {
        if (!tile.stack[i - 1U].alive) {
            tile.stack.erase(tile.stack.begin() + static_cast<std::ptrdiff_t>(i - 1U));
            removed_any = true;
        }
    }
    if (removed_any) {
        for (Block& rem : tile.stack) {
            rem.vz = support_hop_vz(rem.kind);
        }
    }
}

struct TileSweepHit {
    std::int32_t col = 0;
    std::int32_t row = 0;
    std::int32_t face = kFaceLeft;
    double hit_x = 0.0;
    double hit_y = 0.0;
    double dist_sq = std::numeric_limits<double>::infinity();
};

[[nodiscard]] bool find_earliest_tile_hit(
    const std::array<std::array<FieldTile, kFieldRows>, kFieldCols>& grid,
    double prev_x,
    double prev_y,
    double cur_x,
    double cur_y,
    double vx,
    double vy,
    double radius,
    TileSweepHit& out_hit) noexcept {
    const double dx = cur_x - prev_x;
    const double dy = cur_y - prev_y;
    const double min_x = std::min(prev_x, cur_x) - radius;
    const double max_x = std::max(prev_x, cur_x) + radius;
    const double min_y = std::min(prev_y, cur_y) - radius;
    const double max_y = std::max(prev_y, cur_y) + radius;

    const std::int32_t c_min =
        std::clamp<std::int32_t>(static_cast<std::int32_t>(min_x / kTileSize), 0, kFieldCols - 1);
    const std::int32_t c_max =
        std::clamp<std::int32_t>(static_cast<std::int32_t>(max_x / kTileSize), 0, kFieldCols - 1);
    const std::int32_t r_min =
        std::clamp<std::int32_t>(static_cast<std::int32_t>(min_y / kTileSize), 0, kFieldRows - 1);
    const std::int32_t r_max =
        std::clamp<std::int32_t>(static_cast<std::int32_t>(max_y / kTileSize), 0, kFieldRows - 1);

    bool found = false;
    out_hit.dist_sq = std::numeric_limits<double>::infinity();

    auto consider_hit = [&](std::int32_t col,
                            std::int32_t row,
                            std::int32_t face,
                            double hx,
                            double hy) {
        const double d2 = (hx - prev_x) * (hx - prev_x) + (hy - prev_y) * (hy - prev_y);
        if (d2 < out_hit.dist_sq) {
            out_hit.col = col;
            out_hit.row = row;
            out_hit.face = face;
            out_hit.hit_x = hx;
            out_hit.hit_y = hy;
            out_hit.dist_sq = d2;
            found = true;
        }
    };

    for (std::int32_t c = c_min; c <= c_max; ++c) {
        for (std::int32_t r = r_min; r <= r_max; ++r) {
            if (grid[static_cast<std::size_t>(c)][static_cast<std::size_t>(r)].stack.empty()) {
                continue;
            }
            const double left = static_cast<double>(c) * kTileSize - radius;
            const double right = static_cast<double>(c + 1) * kTileSize + radius;
            const double top = static_cast<double>(r) * kTileSize - radius;
            const double bottom = static_cast<double>(r + 1) * kTileSize + radius;

            if (std::abs(dx) > 1e-12) {
                const bool moving_right = (vx >= 0.0);
                const double edge_x = moving_right ? left : right;
                const double t = (edge_x - prev_x) / dx;
                if (t >= 0.0 && t <= 1.0) {
                    const double iy = prev_y + t * dy;
                    if (iy >= top && iy <= bottom) {
                        const double hx = moving_right ? (edge_x - 1e-7) : (edge_x + 1e-7);
                        consider_hit(c, r, moving_right ? kFaceLeft : kFaceRight, hx, iy);
                    }
                }
            }

            if (std::abs(dy) > 1e-12) {
                const bool moving_down = (vy >= 0.0);
                const double edge_y = moving_down ? top : bottom;
                const double t = (edge_y - prev_y) / dy;
                if (t >= 0.0 && t <= 1.0) {
                    const double ix = prev_x + t * dx;
                    if (ix >= left && ix <= right) {
                        const double hy = moving_down ? (edge_y - 1e-7) : (edge_y + 1e-7);
                        consider_hit(c, r, moving_down ? kFaceTop : kFaceBottom, ix, hy);
                    }
                }
            }
        }
    }
    return found;
}

}  // namespace

void TrialSession::set_ball_speed(Ball& ball, double speed) const noexcept {
    const double cur = std::hypot(ball.vx, ball.vy);
    if (cur <= 1e-12) {
        return;
    }
    const double scale = speed / cur;
    ball.vx *= scale;
    ball.vy *= scale;
}

void TrialSession::ensure_min_ball_speed(Ball& ball, double min_speed) const noexcept {
    const double cur = std::hypot(ball.vx, ball.vy);
    if (cur > 1e-12 && cur < min_speed) {
        const double scale = min_speed / cur;
        ball.vx *= scale;
        ball.vy *= scale;
    }
}

void TrialSession::set_ball_smash(Ball& ball) noexcept {
    ball.smash_timer = 70;
    ball.mass = ball.base_mass * 2.0;
    set_ball_speed(ball, 1.0);
}

void TrialSession::cancel_ball_smash(Ball& ball) const noexcept {
    if (ball.smash_timer == 0) {
        return;
    }
    ball.smash_timer = 0;
    ball.mass = ball.base_mass;
    set_ball_speed(ball, ball.base_speed);
}

void TrialSession::tick_paddle_and_sight(const KeyStateTracker& keys,
                                         const KeyConfig& key_config,
                                         const GameData& game_data,
                                         const Localization& localization,
                                         std::vector<AudioCommand>& audio_out) {
    ++paddle_.pinch_anim_tick;

    std::uint8_t up_key = key_config.p1.up;
    std::uint8_t down_key = key_config.p1.down;
    const std::uint8_t action_key = key_config.p1.action[0];

    if (paddle_.is_gauge_active(GaugeKind::Switch)) {
        std::swap(up_key, down_key);
    }

    const bool action_just_pressed = keys.just_pressed(action_key);
    const bool dual_dir_just_pressed =
        game_data.is_sight_type_b() && keys.is_down(up_key) && keys.is_down(down_key) &&
        keys.hold_frames(up_key) < 3U && keys.hold_frames(down_key) < 3U &&
        (keys.just_pressed(up_key) || keys.just_pressed(down_key));
    const bool want_toggle = action_just_pressed || dual_dir_just_pressed;

    if (paddle_.serve_timer > 0) {
        paddle_.sight.visible = true;
        if (want_toggle) {
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Baw));
        }
        if (keys.is_down(up_key)) {
            paddle_.sight.angle =
                std::min(kSightP1MaxAngle, paddle_.sight.angle + kSightStepRad);
        }
        if (keys.is_down(down_key)) {
            paddle_.sight.angle =
                std::max(kSightP1MinAngle, paddle_.sight.angle - kSightStepRad);
        }
        --paddle_.serve_timer;
        if (paddle_.serve_timer == 0) {
            for (std::size_t i = 0; i < balls_.size(); ++i) {
                Ball& ball = balls_[i];
                const double launch_angle = paddle_.sight.angle + 0.2 * static_cast<double>(i);
                const double launch_speed = ball.base_speed * 1.4;
                ball.vx = polar_vx(launch_angle, launch_speed);
                ball.vy = polar_vy(launch_angle, launch_speed);
                ball.endless_timer = 0;
            }
            paddle_.sight.visible = false;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Sight));
            if (mode_ == SinglePlayMode::Gun) {
                apply_falling_item_effect(5, localization, audio_out);
            }
        }
    } else {
        if (want_toggle) {
            if (paddle_.is_gauge_active(GaugeKind::Lock)) {
                const double sx =
                    static_cast<double>(world_to_screen_x(paddle_.x + 3.0, paddle_.y));
                const double sy =
                    static_cast<double>(world_to_screen_y(paddle_.x + 3.0, paddle_.y));
                spawn_text_effect(upper_effects_, sx, sy, "LOCK", 1, 0.07, rng_);
                log_localized(TextKey::LogSightLocked, localization, TextColor::White);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemLock));
            } else {
                paddle_.sight.visible = !paddle_.sight.visible;
                paddle_.sight.angle = kSightP1CenterAngle;
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Sight));
            }
        }

        if (paddle_.sight.visible) {
            if (keys.is_down(up_key)) {
                paddle_.sight.angle =
                    std::min(kSightP1MaxAngle, paddle_.sight.angle + kSightStepRad);
            }
            if (keys.is_down(down_key)) {
                paddle_.sight.angle =
                    std::max(kSightP1MinAngle, paddle_.sight.angle - kSightStepRad);
            }
            if (paddle_.is_gauge_active(GaugeKind::MachineGun)) {
                ++paddle_.mg_fire_tick;
                if ((paddle_.mg_fire_tick % 3) == 0) {
                    const double spread =
                        static_cast<double>(rng_.next_int(1001) - 500) / 10000.0;
                    const double fire_angle = paddle_.sight.angle + spread;
                    const double speed = 8.0 + static_cast<double>(rng_.next_int(100)) / 100.0;
                    Bullet bu;
                    bu.x = paddle_.x - 3.0;
                    bu.y = paddle_.y;
                    bu.prev_x = bu.x;
                    bu.prev_y = bu.y;
                    bu.base_speed = speed;
                    bu.vx = polar_vx(fire_angle, speed);
                    bu.vy = polar_vy(fire_angle, speed);
                    bullets_.push_back(bu);
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::MachineGun));
                }
            }
        } else if (!paddle_.is_gauge_active(GaugeKind::Stop)) {
            if (keys.is_down(up_key)) {
                paddle_.vy -= paddle_.speed;
            }
            if (keys.is_down(down_key)) {
                paddle_.vy += paddle_.speed;
            }
        }
    }

    paddle_.y += paddle_.vy;
    paddle_.vy *= 0.6;
    if (std::abs(paddle_.vy) < 0.05) {
        paddle_.vy = 0.0;
    }

    const double half = paddle_.half_length();
    const double min_y = 12.0 + half;
    const double max_y = 120.0 - half;
    if (paddle_.y < min_y) {
        paddle_.y = min_y;
        paddle_.vy = 0.0;
    } else if (paddle_.y > max_y) {
        paddle_.y = max_y;
        paddle_.vy = 0.0;
    }

    for (auto& g : paddle_.gauges) {
        if (g.remaining > 0) {
            --g.remaining;
        }
    }
    paddle_.active_gauge_order.erase(
        std::remove_if(paddle_.active_gauge_order.begin(),
                       paddle_.active_gauge_order.end(),
                       [&](GaugeKind k) {
                           return paddle_.gauges[static_cast<std::size_t>(k)].remaining <= 0;
                       }),
        paddle_.active_gauge_order.end());

    // Blind spring overlay (0x0040f99b).
    const bool blind_active = paddle_.is_gauge_active(GaugeKind::Blind);
    const double target_x = blind_active ? (paddle_.x - 50.0) : 352.0;
    const double target_y = blind_active ? paddle_.y : -100.0;
    auto step_spring = [&](double& pos, double& vel, double target) {
        const double diff = target - pos;
        if (diff > 0.0) {
            vel += (vel >= 0.0) ? 0.04 : 0.09;
        } else if (diff < 0.0) {
            vel -= (vel <= 0.0) ? 0.04 : 0.09;
        }
        if (std::abs(diff) < 0.5 && std::abs(vel) < 1.0) {
            vel *= 1.0 + static_cast<double>(rng_.next_int(10)) / 10.0;
        }
        pos += vel;
    };
    step_spring(paddle_.blind.x, paddle_.blind.vx, target_x);
    step_spring(paddle_.blind.y, paddle_.blind.vy, target_y);
}

void TrialSession::explode_at(std::int32_t col,
                              std::int32_t row,
                              const KeyItemSet& key_items,
                              const Localization& localization,
                              std::vector<AudioCommand>& audio_out) {
    const double ox = static_cast<double>(world_to_screen_x(col * 12, row * 12));
    const double oy = static_cast<double>(world_to_screen_y(col * 12, row * 12));
    spawn_radial_spark_burst(upper_effects_, ox, oy, 20, 16.0, 8, 12);
    spawn_text_effect(upper_effects_, ox, oy, "BOMB!", 3, 0.07, rng_);

    const std::int32_t c_min = std::max<std::int32_t>(0, col - 2);
    const std::int32_t c_max = std::min<std::int32_t>(kFieldCols - 1, col + 2);
    const std::int32_t r_min = std::max<std::int32_t>(0, row - 2);
    const std::int32_t r_max = std::min<std::int32_t>(kFieldRows - 1, row + 2);

    for (std::int32_t c = c_min; c <= c_max; ++c) {
        for (std::int32_t r = r_min; r <= r_max; ++r) {
            FieldTile& tile = grid_[static_cast<std::size_t>(c)][static_cast<std::size_t>(r)];
            if (c > 0 && c < kFieldCols - 1 && r > 0 && r < kFieldRows - 1) {
                tile.floor.burned = true;
            }
            for (Block& b : tile.stack) {
                if (!b.alive) {
                    continue;
                }
                switch (b.kind) {
                    case BlockKind::Normal:
                        b.alive = false;
                        add_score((current_stage_ / 15 + 1) * 100);
                        audio_out.push_back(AudioCommand::play_sfx(SfxId::Break1));
                        if (&b == &tile.stack.front()) {
                            spawn_block_normal_drop(
                                c * 12.0 + 6.0, r * 12.0 + 6.0, key_items, audio_out);
                        }
                        break;
                    case BlockKind::Hard:
                        add_score(150);
                        --b.hp_index;
                        if (b.hp_index < 0) {
                            b.alive = false;
                            add_score(400);
                            spawn_block_break_stars(tile.local_effects, c, r, b.z, rng_);
                            audio_out.push_back(AudioCommand::play_sfx(SfxId::Poko));
                        }
                        break;
                    case BlockKind::Bomb:
                        if (b.fuse_timer == -1) {
                            b.fuse_timer = 30;
                        }
                        break;
                    case BlockKind::Marble:
                        --b.hp_index;
                        spawn_marble_hit_stars(tile.local_effects, c, r, b.z, rng_);
                        log_localized(TextKey::LogMarbleHit, localization, TextColor::White);
                        audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit2));
                        if (b.hp_index < 0) {
                            b.alive = false;
                            on_marble_broken(b, c, r, key_items, audio_out);
                        }
                        break;
                    case BlockKind::WallRyman:
                        if (b.ryman_drop_y == 0.0) {
                            b.ryman_drop_ay = (rng_.next_int(60) == 0) ? -0.17 : 0.20;
                            add_score(700);
                            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
                        }
                        break;
                    default:
                        break;
                }
            }
            prune_dead_blocks(tile);
        }
    }

    const double center_x = static_cast<double>(col * 12 + 6);
    const double center_y = static_cast<double>(row * 12 + 6);
    const std::size_t enemy_count = enemies_.size();
    for (std::size_t i = 0; i < enemy_count; ++i) {
        EnemyEntity& enemy = enemies_[i];
        if (!enemy.alive) {
            continue;
        }
        const double dist = std::hypot(center_x - enemy.x, center_y - enemy.y);
        if (dist < enemy.radius + 30.0) {
            on_enemy_bombed(enemy, localization, audio_out);
        }
    }
}

void TrialSession::tick_tiles_and_blocks(const KeyItemSet& key_items,
                                         const Localization& localization,
                                         std::vector<AudioCommand>& audio_out) {
    struct PendingBomb {
        std::int32_t col;
        std::int32_t row;
        bool alt_sfx;
    };
    std::vector<PendingBomb> detonations;

    for (std::int32_t c = 0; c < kFieldCols; ++c) {
        for (std::int32_t r = 0; r < kFieldRows; ++r) {
            FieldTile& tile = grid_[static_cast<std::size_t>(c)][static_cast<std::size_t>(r)];

            if (tile.floor.is_life_tile && tile.floor.life_player == 0) {
                const std::int32_t lit = ((10 - r) <= paddle_.life) ? 1 : 0;
                if (tile.floor.prev_lit != -1 && tile.floor.prev_lit != lit) {
                    spawn_life_tile_change_stars(tile.local_effects, c, r, 0, lit == 1, rng_);
                }
                tile.floor.prev_lit = lit;
            }

            for (std::size_t s = 0; s < tile.stack.size(); ++s) {
                Block& b = tile.stack[s];
                if (!b.alive) {
                    continue;
                }
                const double support_z = (s > 0U) ? tile.stack[s - 1U].top_z() : 0.0;
                if (b.z < support_z) {
                    b.z = support_z;
                }
                if (b.z != support_z) {
                    b.vz = std::max(b.vz - 1.2, -40.0);
                    if (b.vz >= 0.0) {
                        b.z += b.vz;
                    } else if (b.z + b.vz <= support_z) {
                        if (s == 0U || tile.stack[s - 1U].vz == 0.0) {
                            audio_out.push_back(AudioCommand::play_sfx(SfxId::Drop));
                        }
                        b.z = support_z;
                    } else {
                        b.z += b.vz;
                    }
                }

                if (b.frame_count > 1 && b.kind != BlockKind::Slider) {
                    ++b.anim_tick;
                    if (b.anim_tick >= b.anim_delay) {
                        b.anim_tick = 0;
                        b.anim_frame = (b.anim_frame + 1) % b.frame_count;
                    }
                }
                if (b.kind == BlockKind::Marble) {
                    ++b.bob_phase;
                }
                if (b.kind == BlockKind::WallRyman && b.ryman_drop_y > -1000.0 &&
                    b.ryman_drop_y < 1000.0) {
                    b.ryman_drop_vy += b.ryman_drop_ay;
                    b.ryman_drop_y += b.ryman_drop_vy;
                }
                if (b.kind == BlockKind::Goki && rng_.next_int(100) == 0 &&
                    total_movable_count() < 20) {
                    enemies_.push_back(
                        make_enemy(EnemyKind::Goki, c * 12.0 + 6.0, r * 12.0 + 6.0, rng_));
                }
                if (b.kind == BlockKind::Bomb && b.fuse_timer > 0) {
                    --b.fuse_timer;
                    if (b.fuse_timer == 0) {
                        b.alive = false;
                        b.fuse_timer = -1;
                        detonations.push_back(PendingBomb{c, r, b.bomb_sfx_alt});
                    }
                }
            }
            prune_dead_blocks(tile);
        }
    }

    for (const PendingBomb& d : detonations) {
        add_score(350);
        log_localized(TextKey::LogBombChain, localization, TextColor::Red);
        audio_out.push_back(
            AudioCommand::play_sfx(d.alt_sfx ? SfxId::Bomb2 : SfxId::Bomb1));
        explode_at(d.col, d.row, key_items, localization, audio_out);
    }
}

void TrialSession::on_slider_ball_hit(Ball& ball,
                                      std::int32_t face,
                                      std::int32_t slider_player,
                                      const KeyItemSet& key_items,
                                      const Localization& localization,
                                      std::vector<AudioCommand>& audio_out) {
    reflect_velocity(ball.vx, ball.vy, face);
    if (std::abs(ball.vx) > 1e-12 && std::abs(ball.vy / ball.vx) > 2.0) {
        ball.vx *= 3.0;
        ball.vy *= 0.25;
    }
    cancel_ball_smash(ball);

    if (slider_player != 0) {
        return;  // P2 wall in 1P mode acts as solid reflector.
    }

    ball.endless_timer = 0;

    if (paddle_.contains_ball_y(ball.y)) {
        if (paddle_.sight.visible) {
            set_ball_smash(ball);
            const double spd = std::hypot(ball.vx, ball.vy);
            ball.vx = polar_vx(paddle_.sight.angle, spd);
            ball.vy = polar_vy(paddle_.sight.angle, spd);
            paddle_.sight.visible = false;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Sight));
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Smash));
        } else {
            ball.vy += paddle_.vy * 0.4;
        }
        return;
    }

    set_ball_speed(ball, ball.base_speed);

    if (paddle_.is_gauge_active(GaugeKind::Barrier)) {
        ball.vx *= 1.1;
        ensure_min_ball_speed(ball, 2.0 * ball.base_speed);
        set_ball_smash(ball);
        log_localized(TextKey::LogBarrierReflect, localization, TextColor::White);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Barrier));
        return;
    }

    if (ball.owner == 1 || ball.owner == 3) {
        if (key_items.is_equipped(21U) && rng_.next_int(4) == 0) {  // BallMiss passive
            log_localized(TextKey::LogKeyBallMiss, localization, TextColor::Cyan);
            spawn_hotbar_particles(21U);
            const double sx = static_cast<double>(world_to_screen_x(ball.x, ball.y));
            const double sy = static_cast<double>(world_to_screen_y(ball.x, ball.y));
            spawn_radial_star1_burst(upper_effects_, sx, sy, 13, 10.0, 0, 12);
            spawn_text_effect(upper_effects_, sx, sy, "MISS", 3, 0.07, rng_);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Miss));
        } else {
            add_paddle_life(-1, audio_out);
            const double sx = static_cast<double>(world_to_screen_x(kP1BarX, ball.y));
            const double sy = static_cast<double>(world_to_screen_y(kP1BarX, ball.y));
            spawn_radial_spark_burst(upper_effects_, sx, sy, 13, 14.0, 8, 12);
            spawn_text_effect(upper_effects_, sx, sy, "-1", 1, 0.07, rng_);
            log_localized(TextKey::LogOneDamage, localization, TextColor::White);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
        }
        ball.vx *= 1.1;
        ensure_min_ball_speed(ball, 2.0 * ball.base_speed);
    } else {
        const double sx = static_cast<double>(world_to_screen_x(ball.x, ball.y));
        const double sy = static_cast<double>(world_to_screen_y(ball.x, ball.y));
        spawn_radial_star1_burst(upper_effects_, sx, sy, 13, 10.0, 0, 12);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Miss));
        ball.vx *= 1.1;
        ensure_min_ball_speed(ball, 2.0 * ball.base_speed);
    }
}

void TrialSession::on_tile_hit_by_ball(FieldTile& tile,
                                       Ball& ball,
                                       std::int32_t face,
                                       const KeyItemSet& key_items,
                                       const Localization& localization,
                                       std::vector<AudioCommand>& audio_out) {
    if (tile.stack.empty()) {
        return;
    }

    if (tile.stack[0].z != 0.0) {
        reflect_velocity(ball.vx, ball.vy, face);
        cancel_ball_smash(ball);
        return;
    }

    bool triggered_bomb = false;
    bool bomb_alt = false;

    auto hit_stack_index = [&](auto& self, std::size_t idx) -> void {
        if (idx >= tile.stack.size()) {
            return;
        }
        Block& b = tile.stack[idx];
        if (!b.alive) {
            return;
        }

        switch (b.kind) {
            case BlockKind::Normal: {
                b.alive = false;
                spawn_block_break_stars(tile.local_effects, tile.col, tile.row, b.z, rng_);
                if (idx == 0U) {
                    spawn_block_normal_drop(
                        tile.col * 12.0 + 6.0, tile.row * 12.0 + 6.0, key_items, audio_out);
                }
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Break1));
                add_score((current_stage_ / 15 + 1) * 100);
                // Single-layer Normal blocks pierce without reflecting (0x0042d6a1).
                if (idx + 1U < tile.stack.size()) {
                    if (ball.is_smash()) {
                        self(self, idx + 1U);
                        if (idx == 0U) {
                            cancel_ball_smash(ball);
                        }
                    }
                    if (idx == 0U) {
                        reflect_velocity(ball.vx, ball.vy, face);
                    }
                }
                break;
            }

            case BlockKind::Hard:
                if (idx == 0U) {
                    cancel_ball_smash(ball);
                    reflect_velocity(ball.vx, ball.vy, face);
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Poko));
                    add_score(150);
                    --b.hp_index;
                    if (b.hp_index < 0) {
                        b.alive = false;
                        spawn_block_break_stars(tile.local_effects, tile.col, tile.row, b.z, rng_);
                        add_score(400);
                    }
                }
                break;

            case BlockKind::Bomb:
                if (idx + 1U < tile.stack.size() && ball.is_smash()) {
                    self(self, idx + 1U);
                }
                if (idx == 0U) {
                    b.alive = false;
                    b.fuse_timer = 0;
                    reflect_velocity(ball.vx, ball.vy, face);
                    cancel_ball_smash(ball);
                    add_score(350);
                    log_localized(TextKey::LogBomb, localization, TextColor::Red);
                    bomb_alt = b.bomb_sfx_alt;
                    triggered_bomb = true;
                }
                break;

            case BlockKind::PlusItem:
                if (idx == 0U) {
                    const bool smash = ball.is_smash();
                    reflect_velocity(ball.vx, ball.vy, face);
                    if (smash) {
                        cancel_ball_smash(ball);
                        b.alive = false;
                        spawn_block_break_stars(tile.local_effects, tile.col, tile.row, b.z, rng_);
                        spawn_plus_item_drop(tile.col * 12.0 + 6.0, tile.row * 12.0 + 6.0, audio_out);
                        log_localized(TextKey::LogPresentGet, localization, TextColor::Green);
                        add_score(2000);
                    } else {
                        b.vz = 8.0;
                    }
                }
                break;

            case BlockKind::MinusItem:
                if (idx == 0U) {
                    const bool smash = ball.is_smash();
                    reflect_velocity(ball.vx, ball.vy, face);
                    if (smash) {
                        cancel_ball_smash(ball);
                        b.alive = false;
                        spawn_block_break_stars(tile.local_effects, tile.col, tile.row, b.z, rng_);
                        spawn_minus_item_burst(
                            tile.col * 12.0 + 6.0, tile.row * 12.0 + 6.0, audio_out);
                        log_localized(TextKey::LogBlackBoxBroken, localization, TextColor::Red);
                        add_score(2000);
                    } else {
                        b.vz = 8.0;
                    }
                }
                break;

            case BlockKind::Goki:
                if (idx + 1U < tile.stack.size() && ball.is_smash()) {
                    self(self, idx + 1U);
                }
                if (idx == 0U) {
                    const bool smash = ball.is_smash();
                    reflect_velocity(ball.vx, ball.vy, face);
                    if (smash) {
                        cancel_ball_smash(ball);
                        b.alive = false;
                        spawn_block_break_stars(tile.local_effects, tile.col, tile.row, b.z, rng_);
                        audio_out.push_back(AudioCommand::play_sfx(SfxId::Break1));
                        log_localized(TextKey::LogGokiHouseBroken, localization, TextColor::Red);
                        add_score(1600);
                        for (int g = 0; g < 20; ++g) {
                            enemies_.push_back(make_enemy(EnemyKind::Goki,
                                                          tile.col * 12.0 + 6.0,
                                                          tile.row * 12.0 + 6.0,
                                                          rng_));
                        }
                    } else {
                        b.vz = 8.0;
                    }
                }
                break;

            case BlockKind::Marble:
                if (idx == 0U) {
                    cancel_ball_smash(ball);
                    reflect_velocity(ball.vx, ball.vy, face);
                    --b.hp_index;
                    spawn_marble_hit_stars(tile.local_effects, tile.col, tile.row, b.z, rng_);
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit2));
                    log_localized(TextKey::LogMarbleHit, localization, TextColor::White);
                    if (b.hp_index < 0) {
                        b.alive = false;
                        on_marble_broken(b, tile.col, tile.row, key_items, audio_out);
                    }
                }
                break;

            case BlockKind::Wall:
            case BlockKind::WallRyman:
                if (std::abs(ball.vx) < 0.6 && ball.x < 204.0) {
                    ball.vx *= 10.0;
                    set_ball_speed(ball, ball.base_speed);
                }
                reflect_velocity(ball.vx, ball.vy, face);
                if (b.kind == BlockKind::WallRyman && b.ryman_drop_y == 0.0 && ball.is_smash()) {
                    b.ryman_drop_ay = (rng_.next_int(60) == 0) ? -0.2 : 0.25;
                    add_score(1000);
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
                }
                break;

            case BlockKind::Slider:
                on_slider_ball_hit(
                    ball, face, b.slider_player, key_items, localization, audio_out);
                break;

            case BlockKind::ItemBox:
                reflect_velocity(ball.vx, ball.vy, face);
                break;
        }
    };

    hit_stack_index(hit_stack_index, 0U);
    prune_dead_blocks(tile);

    if (triggered_bomb) {
        audio_out.push_back(
            AudioCommand::play_sfx(bomb_alt ? SfxId::Bomb2 : SfxId::Bomb1));
        explode_at(tile.col, tile.row, key_items, localization, audio_out);
    }
}

void TrialSession::on_tile_hit_by_bullet(FieldTile& tile,
                                         Bullet& bullet,
                                         std::int32_t face,
                                         const KeyItemSet& key_items,
                                         const Localization& localization,
                                         std::vector<AudioCommand>& audio_out) {
    (void)face;
    bullet.alive = false;
    audio_out.push_back(AudioCommand::play_sfx(SfxId::Bullet));

    if (tile.stack.empty() || tile.stack[0].z != 0.0) {
        return;
    }

    Block& b = tile.stack[0];
    bool triggered_bomb = false;
    bool bomb_alt = false;

    switch (b.kind) {
        case BlockKind::Normal:
            b.alive = false;
            spawn_block_break_stars(tile.local_effects, tile.col, tile.row, b.z, rng_);
            spawn_block_normal_drop(
                tile.col * 12.0 + 6.0, tile.row * 12.0 + 6.0, key_items, audio_out);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Break1));
            add_score((current_stage_ / 15 + 1) * 100);
            break;

        case BlockKind::Hard:
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Poko));
            add_score(150);
            --b.hp_index;
            if (b.hp_index < 0) {
                b.alive = false;
                spawn_block_break_stars(tile.local_effects, tile.col, tile.row, b.z, rng_);
                add_score(400);
            }
            break;

        case BlockKind::Bomb:
            b.alive = false;
            b.fuse_timer = 0;
            add_score(350);
            log_localized(TextKey::LogBomb, localization, TextColor::Red);
            bomb_alt = b.bomb_sfx_alt;
            triggered_bomb = true;
            break;

        case BlockKind::Marble:
            --b.hp_index;
            spawn_marble_hit_stars(tile.local_effects, tile.col, tile.row, b.z, rng_);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit2));
            log_localized(TextKey::LogMarbleHit, localization, TextColor::White);
            if (b.hp_index < 0) {
                b.alive = false;
                on_marble_broken(b, tile.col, tile.row, key_items, audio_out);
            }
            break;

        case BlockKind::WallRyman:
            if (b.ryman_drop_y == 0.0) {
                b.ryman_drop_ay = (rng_.next_int(60) == 0) ? -0.2 : 0.25;
                add_score(1000);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            }
            break;

        default:
            break;
    }

    prune_dead_blocks(tile);

    if (triggered_bomb) {
        audio_out.push_back(
            AudioCommand::play_sfx(bomb_alt ? SfxId::Bomb2 : SfxId::Bomb1));
        explode_at(tile.col, tile.row, key_items, localization, audio_out);
    }
}

void TrialSession::tick_balls_and_bullets(const KeyItemSet& key_items,
                                          const Localization& localization,
                                          std::vector<AudioCommand>& audio_out) {
    const bool slow_ball = key_items.is_equipped(25U);
    const double base_growth = (mode_ == SinglePlayMode::Speed)
                                   ? (slow_ball ? 0.00018 : 0.0003)
                                   : (slow_ball ? 0.000018 : 0.00003);

    for (Ball& ball : balls_) {
        if (!ball.alive) {
            continue;
        }
        ball.prev_x = ball.x;
        ball.prev_y = ball.y;
        ball.x += ball.vx;
        ball.y += ball.vy;

        const double cur_speed = std::hypot(ball.vx, ball.vy);
        if (cur_speed > 1e-12) {
            if (ball.smash_timer > 0 && cur_speed < ball.smash_max_speed) {
                ball.vx *= 1.35;
                ball.vy *= 1.35;
            } else if (cur_speed < ball.base_speed) {
                ball.vx *= 1.05;
                ball.vy *= 1.05;
            } else if (cur_speed > ball.base_speed) {
                ball.vx *= 0.96;
                ball.vy *= 0.96;
            }
        }

        ball.base_speed += base_growth;

        if (ball.smash_timer > 0) {
            const std::int32_t trail_color =
                (ball.owner == 0) ? 3 : ((ball.owner == 1) ? 1 : 8);
            const double sx = static_cast<double>(world_to_screen_x(ball.x, ball.y));
            const double sy = static_cast<double>(world_to_screen_y(ball.x, ball.y));
            for (int k = 0; k < 5; ++k) {
                spawn_star_particle(lower_effects_,
                                    EffectKind::Star1,
                                    sx + static_cast<double>(rng_.next_sym(3)),
                                    sy + static_cast<double>(rng_.next_sym(3)),
                                    static_cast<double>(rng_.next_sym(10)) / 10.0,
                                    static_cast<double>(rng_.next_sym(10)) / 10.0,
                                    trail_color,
                                    12);
            }
            --ball.smash_timer;
            if (ball.smash_timer == 0) {
                ball.mass = ball.base_mass;
            }
        }

        if (paddle_.serve_timer <= 0) {
            ++ball.endless_timer;
            if (ball.endless_timer == 900) {
                log_localized(TextKey::LogEndless3, localization, TextColor::White);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            } else if (ball.endless_timer == 960) {
                log_localized(TextKey::LogEndless2, localization, TextColor::White);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            } else if (ball.endless_timer == 1020) {
                log_localized(TextKey::LogEndless1, localization, TextColor::White);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            } else if (ball.endless_timer >= 1080) {
                const double rand_angle =
                    static_cast<double>(rng_.next_int(10000)) / 100.0 + 0.01;
                const double blast_speed = ball.base_speed * 3.5;
                ball.vx = polar_vx(rand_angle, blast_speed);
                ball.vy = polar_vy(rand_angle, blast_speed);
                ball.endless_timer = 0;
                log_localized(TextKey::LogEndlessBlast, localization, TextColor::White);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Break1));
            }
        }

        TileSweepHit hit;
        if (find_earliest_tile_hit(grid_,
                                   ball.prev_x,
                                   ball.prev_y,
                                   ball.x,
                                   ball.y,
                                   ball.vx,
                                   ball.vy,
                                   ball.radius,
                                   hit)) {
            ball.x = hit.hit_x;
            ball.y = hit.hit_y;
            ball.prev_x = hit.hit_x;
            ball.prev_y = hit.hit_y;
            on_tile_hit_by_ball(
                grid_[static_cast<std::size_t>(hit.col)][static_cast<std::size_t>(hit.row)],
                ball,
                hit.face,
                key_items,
                localization,
                audio_out);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit1));
        }

        // Fallback perimeter guard if a multi-sphere impulse pushed a ball outside [0, 252] x [0, 132].
        if (ball.x < -1.0) {
            ball.x = 12.0 + ball.radius + 1e-4;
            ball.vx = std::abs(ball.vx);
        } else if (ball.x > 253.0) {
            ball.x = kP1BarX - ball.radius - 1e-4;
            ball.vx = -std::abs(ball.vx);
        }
        if (ball.y < -1.0) {
            ball.y = 12.0 + ball.radius + 1e-4;
            ball.vy = std::abs(ball.vy);
        } else if (ball.y > 133.0) {
            ball.y = 120.0 - ball.radius - 1e-4;
            ball.vy = -std::abs(ball.vy);
        }
    }

    for (Bullet& bu : bullets_) {
        if (!bu.alive) {
            continue;
        }
        bu.prev_x = bu.x;
        bu.prev_y = bu.y;
        bu.x += bu.vx;
        bu.y += bu.vy;

        const double spd = std::hypot(bu.vx, bu.vy);
        if (spd > 1e-12) {
            if (spd < bu.base_speed) {
                bu.vx *= 1.05;
                bu.vy *= 1.05;
            } else if (spd > bu.base_speed) {
                bu.vx *= 0.98;
                bu.vy *= 0.98;
            }
        }

        TileSweepHit hit;
        if (find_earliest_tile_hit(grid_,
                                   bu.prev_x,
                                   bu.prev_y,
                                   bu.x,
                                   bu.y,
                                   bu.vx,
                                   bu.vy,
                                   bu.radius,
                                   hit)) {
            bu.x = hit.hit_x;
            bu.y = hit.hit_y;
            on_tile_hit_by_bullet(
                grid_[static_cast<std::size_t>(hit.col)][static_cast<std::size_t>(hit.row)],
                bu,
                hit.face,
                key_items,
                localization,
                audio_out);
        } else if (bu.x < 0.0 || bu.x > 252.0 || bu.y < 0.0 || bu.y > 132.0) {
            bu.alive = false;
        }
    }

    resolve_enemy_sphere_hits(key_items, localization, audio_out);

    bullets_.erase(std::remove_if(bullets_.begin(),
                                  bullets_.end(),
                                  [](const Bullet& b) { return !b.alive; }),
                   bullets_.end());
}

}  // namespace smashset
