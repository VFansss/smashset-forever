#include "game/vs/vs_session.hpp"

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

void reflect_velocity(double& vx, double& vy, std::int32_t face) noexcept {
    if (face == kFaceTop || face == kFaceBottom) {
        vy = -vy;
    } else {
        vx = -vx;
    }
}

[[nodiscard]] double item_sine(std::int32_t tick) noexcept {
    const double t1 = (2.0 * kPi * static_cast<double>(tick)) / 100.0;
    return std::sin(t1);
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
            rem.vz = (rem.kind == BlockKind::ItemBox) ? 8.0 : 15.0;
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

bool collide_spheres(double x1,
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
                     double r2) noexcept {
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
}

constexpr std::array<WeightedEntry, 9> kNegativeWeights{{
    {6, 4},    // Death
    {7, 12},   // Damage1
    {8, 6},    // Damage3
    {9, 10},   // Slow
    {10, 12},  // Short
    {11, 10},  // Blind
    {12, 12},  // Switch
    {13, 12},  // Stop
    {14, 12},  // Lock
}};

}  // namespace

void VsSession::set_ball_speed(Ball& ball, double speed) noexcept {
    const double cur = std::hypot(ball.vx, ball.vy);
    if (cur <= 1e-12) {
        return;
    }
    const double scale = speed / cur;
    ball.vx *= scale;
    ball.vy *= scale;
}

void VsSession::ensure_min_ball_speed(Ball& ball, double min_speed) noexcept {
    const double cur = std::hypot(ball.vx, ball.vy);
    if (cur > 1e-12 && cur < min_speed) {
        const double scale = min_speed / cur;
        ball.vx *= scale;
        ball.vy *= scale;
    }
}

void VsSession::set_ball_smash(Ball& ball) noexcept {
    ball.smash_timer = 70;
    ball.mass = ball.base_mass * 2.0;
    set_ball_speed(ball, 1.0);
}

void VsSession::cancel_ball_smash(Ball& ball) noexcept {
    if (ball.smash_timer == 0) {
        return;
    }
    ball.smash_timer = 0;
    ball.mass = ball.base_mass;
    set_ball_speed(ball, ball.base_speed);
}

std::optional<VsTileContact> VsSession::trace_tiles(
    double x, double y, double vx, double vy, double radius) const noexcept {
    TileSweepHit hit;
    if (!find_earliest_tile_hit(grid_, x, y, x + vx, y + vy, vx, vy, radius, hit)) {
        return std::nullopt;
    }
    const auto& block = tile(hit.col, hit.row).stack.front();
    return VsTileContact{hit.hit_x, hit.hit_y, hit.face == kFaceTop || hit.face == kFaceBottom,
                         block.kind, block.slider_player};
}

namespace {

VsPaddleCommands read_paddle_commands(const KeyStateTracker& keys,
                                      const PlayerKeyBindings& bindings,
                                      bool sight_type_b) noexcept {
    const auto up = bindings.up;
    const auto down = bindings.down;
    const bool chord = sight_type_b && keys.is_down(up) && keys.is_down(down) &&
                       keys.hold_frames(up) < 3U && keys.hold_frames(down) < 3U &&
                       (keys.just_pressed(up) || keys.just_pressed(down));
    return {keys.is_down(up), keys.is_down(down), keys.just_pressed(bindings.action[0]) || chord};
}

}  // namespace

void VsSession::tick_paddles(const KeyStateTracker& keys,
                             const KeyConfig& key_config,
                             const GameData& game_data,
                             const Localization& localization,
                             std::vector<AudioCommand>& audio_out) {
    const auto p2_commands = has_cpu() ? cpu_.decide(*this, 1)
                                       : read_paddle_commands(keys, key_config.p2,
                                                              game_data.is_sight_type_b());
    tick_player_paddle(0, p1_, read_paddle_commands(keys, key_config.p1, game_data.is_sight_type_b()),
                       localization, audio_out);
    tick_player_paddle(1, p2_, p2_commands, localization, audio_out);
}

void VsSession::tick_player_paddle(std::int32_t player_id,
                                   PaddleState& p,
                                   VsPaddleCommands commands,
                                   const Localization& localization,
                                   std::vector<AudioCommand>& audio_out) {
    ++p.pinch_anim_tick;

    if (p.is_gauge_active(GaugeKind::Switch)) {
        std::swap(commands.up, commands.down);
    }
    const bool want_toggle = commands.action_pressed;

    const double min_ang = (player_id == 0) ? kSightP1MinAngle : kSightP2MinAngle;
    const double max_ang = (player_id == 0) ? kSightP1MaxAngle : kSightP2MaxAngle;
    const double center_ang = (player_id == 0) ? kSightP1CenterAngle : kSightP2CenterAngle;
    const double center_x = (player_id == 0) ? (p.x + 3.0) : (p.x + 9.0);

    auto steer_sight = [&]() {
        if (player_id == 0) {
            if (commands.up) {
                p.sight.angle = std::min(max_ang, p.sight.angle + kSightStepRad);
            }
            if (commands.down) {
                p.sight.angle = std::max(min_ang, p.sight.angle - kSightStepRad);
            }
        } else {
            // P2 Sight mirrors along +X (0x0040d119): Down increases toward +Y, Up decreases.
            if (commands.down) {
                p.sight.angle = std::min(max_ang, p.sight.angle + kSightStepRad);
            }
            if (commands.up) {
                p.sight.angle = std::max(min_ang, p.sight.angle - kSightStepRad);
            }
        }
    };

    if (p.serve_timer > 0) {
        p.sight.visible = true;
        if (want_toggle) {
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Baw));
        }
        steer_sight();
        --p.serve_timer;
        if (p.serve_timer == 0) {
            for (Ball& ball : balls_) {
                if (ball.owner == player_id) {
                    const double launch_speed = ball.base_speed * 1.4;
                    ball.vx = polar_vx(p.sight.angle, launch_speed);
                    ball.vy = polar_vy(p.sight.angle, launch_speed);
                    ball.endless_timer = 0;
                }
            }
            p.sight.visible = false;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Sight));
            if (rule_ == VsRule::Gun) {
                apply_falling_item_effect(player_id, p, 5, localization, audio_out);
            } else if (rule_ == VsRule::Survival) {
                apply_falling_item_effect(player_id, p, 14, localization, audio_out);
            }
        }
    } else {
        if (want_toggle) {
            if (p.is_gauge_active(GaugeKind::Lock)) {
                const double sx = static_cast<double>(world_to_screen_x(center_x, p.y));
                const double sy = static_cast<double>(world_to_screen_y(center_x, p.y));
                spawn_text_effect(
                    upper_effects_, sx, sy, "LOCK", (player_id == 0) ? 1 : 2, 0.07, rng_);
                log_localized(TextKey::LogSightLocked, localization, TextColor::White);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemLock));
            } else {
                p.sight.visible = !p.sight.visible;
                p.sight.angle = center_ang;
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Sight));
            }
        }

        if (p.sight.visible) {
            steer_sight();
            if (p.is_gauge_active(GaugeKind::MachineGun)) {
                ++p.mg_fire_tick;
                if ((p.mg_fire_tick % 3) == 0) {
                    const double spread =
                        static_cast<double>(rng_.next_int(1001) - 500) / 10000.0;
                    const double fire_angle = p.sight.angle + spread;
                    const double speed = 8.0 + static_cast<double>(rng_.next_int(100)) / 100.0;
                    Bullet bu;
                    bu.x = (player_id == 0) ? (p.x - 3.0) : (p.x + 15.0);
                    bu.y = p.y;
                    bu.prev_x = bu.x;
                    bu.prev_y = bu.y;
                    bu.base_speed = speed;
                    bu.vx = polar_vx(fire_angle, speed);
                    bu.vy = polar_vy(fire_angle, speed);
                    bullets_.push_back(bu);
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::MachineGun));
                }
            }
        } else if (!p.is_gauge_active(GaugeKind::Stop)) {
            if (commands.up) {
                p.vy -= p.speed;
            }
            if (commands.down) {
                p.vy += p.speed;
            }
        }
    }

    p.y += p.vy;
    p.vy *= 0.6;
    if (std::abs(p.vy) < 0.05) {
        p.vy = 0.0;
    }

    const double half = p.half_length();
    const double min_y = 12.0 + half;
    const double max_y = 120.0 - half;
    if (p.y < min_y) {
        p.y = min_y;
        p.vy = 0.0;
    } else if (p.y > max_y) {
        p.y = max_y;
        p.vy = 0.0;
    }

    for (std::size_t gi = 0; gi < kGaugeCount; ++gi) {
        if (rule_ == VsRule::Gun && gi == static_cast<std::size_t>(GaugeKind::MachineGun)) {
            continue;
        }
        if (rule_ == VsRule::Survival && gi == static_cast<std::size_t>(GaugeKind::Lock)) {
            continue;
        }
        if (p.gauges[gi].remaining > 0) {
            --p.gauges[gi].remaining;
        }
    }
    p.active_gauge_order.erase(
        std::remove_if(p.active_gauge_order.begin(),
                       p.active_gauge_order.end(),
                       [&](GaugeKind k) {
                           return p.gauges[static_cast<std::size_t>(k)].remaining <= 0;
                       }),
        p.active_gauge_order.end());

    const bool blind_active = p.is_gauge_active(GaugeKind::Blind);
    const double home_x = (player_id == 0) ? 352.0 : -100.0;
    const double active_x = (player_id == 0) ? (p.x - 50.0) : (p.x + 12.0 + 50.0);
    const double target_x = blind_active ? active_x : home_x;
    const double target_y = blind_active ? p.y : -100.0;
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
    step_spring(p.blind.x, p.blind.vx, target_x);
    step_spring(p.blind.y, p.blind.vy, target_y);
}

void VsSession::tick_tiles_and_item_box(std::vector<AudioCommand>& audio_out) {
    for (std::int32_t c = 0; c < kFieldCols; ++c) {
        for (std::int32_t r = 0; r < kFieldRows; ++r) {
            FieldTile& tile =
                grid_[static_cast<std::size_t>(c)][static_cast<std::size_t>(r)];

            if (tile.floor.is_life_tile) {
                const std::int32_t life =
                    (tile.floor.life_player == 0) ? p1_.life : p2_.life;
                const std::int32_t lit = ((10 - r) <= life) ? 1 : 0;
                if (tile.floor.prev_lit != -1 && tile.floor.prev_lit != lit) {
                    spawn_life_tile_change_stars(
                        tile.local_effects, c, r, tile.floor.life_player, lit == 1, rng_);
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

                if (b.kind == BlockKind::WallRyman && b.ryman_drop_y > -1000.0 &&
                    b.ryman_drop_y < 1000.0) {
                    b.ryman_drop_vy += b.ryman_drop_ay;
                    b.ryman_drop_y += b.ryman_drop_vy;
                }

                if (b.kind == BlockKind::ItemBox && rule_ == VsRule::Survival) {
                    ++survival_tick_;
                    if (survival_interval_ > 0 && (survival_tick_ % survival_interval_) == 0 &&
                        p1_.serve_timer <= 0) {
                        constexpr std::array<WeightedEntry, 8> kSurvivalWeights{{
                            {1, 5},    // Recover1
                            {3, 2},    // Quick
                            {4, 2},    // Long
                            {6, 2},    // Death
                            {7, 80},   // Damage1
                            {9, 2},    // Slow
                            {10, 1},   // Short
                            {13, 1},   // Stop
                        }};
                        constexpr std::array<std::pair<std::int32_t, std::int32_t>, 6> kPairs{{
                            {2, 3},
                            {3, 2},
                            {4, 5},
                            {5, 4},
                            {6, 7},
                            {7, 6},
                        }};
                        const std::int32_t item_id = pick_weighted(kSurvivalWeights, rng_);
                        const auto pair =
                            kPairs[static_cast<std::size_t>(rng_.next_int(6))];
                        spawn_item_with_pattern(126.0, 66.0, item_id, pair.first, 1, &audio_out);
                        spawn_item_with_pattern(126.0, 66.0, item_id, pair.second, -1, &audio_out);

                        const std::int32_t pace_roll = rng_.next_int(20);
                        if (pace_roll == 1) {
                            survival_interval_ = 55;
                        } else if (pace_roll == 2) {
                            survival_interval_ = 42;
                        } else if (pace_roll == 3) {
                            survival_interval_ = 30;
                        }
                        b.vz = 8.0;
                    }
                }
            }
            prune_dead_blocks(tile);
        }
    }
}

void VsSession::spawn_item_with_pattern(double x,
                                        double y,
                                        std::int32_t item_id,
                                        std::int32_t pattern,
                                        std::int32_t dir,
                                        std::vector<AudioCommand>* audio_out) {
    FallingItem item;
    item.item_id = item_id;
    item.x = x;
    item.y = y;
    item.move_pattern = (item_id == 6 && pattern == 1) ? 0 : pattern;
    item.dir = dir;
    items_.push_back(item);
    if (audio_out != nullptr) {
        audio_out->push_back(AudioCommand::play_sfx(SfxId::ItemOpen));
    }
}

void VsSession::spawn_random_item(double x,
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
    spawn_item_with_pattern(x, y, item_id, pattern, dir, audio_out);
}

void VsSession::spawn_item_box_drops(std::int32_t dir, std::vector<AudioCommand>& audio_out) {
    if (rule_ == VsRule::Panic) {
        const std::int32_t roll = rng_.next_int(5);
        constexpr std::array<WeightedEntry, 6> kPanicPositive{{
            {0, 10},  // Barrier
            {1, 30},  // Recover1
            {2, 3},   // Recover3
            {3, 10},  // Quick
            {4, 10},  // Long
            {5, 1},   // MachineGun
        }};
        for (int k = 0; k < 3; ++k) {
            const std::int32_t pat = (k * 2 + 2) + rng_.next_int(2);
            std::int32_t item_id = 6;
            if (roll == 0) {
                item_id = pick_weighted(kPanicPositive, rng_);
            } else if (roll == 1) {
                item_id = 6;  // Triple Death!
            } else {
                item_id = pick_weighted(kNegativeWeights, rng_);
            }
            spawn_item_with_pattern(126.0, 66.0, item_id, pat, dir, &audio_out);
        }
        return;
    }

    constexpr std::array<WeightedEntry, 15> kNormalBoxWeights{{
        {0, 6},    // Barrier
        {1, 6},    // Recover1
        {2, 2},    // Recover3
        {3, 8},    // Quick
        {4, 6},    // Long
        {5, 1},    // MachineGun
        {6, 4},    // Death
        {7, 12},   // Damage1
        {8, 6},    // Damage3
        {9, 10},   // Slow
        {10, 12},  // Short
        {11, 10},  // Blind
        {12, 12},  // Switch
        {13, 12},  // Stop
        {14, 12},  // Lock
    }};
    spawn_random_item(126.0, 66.0, pick_weighted(kNormalBoxWeights, rng_), dir, &audio_out);
}

void VsSession::spawn_panic_slider_items(std::int32_t hit_player_id,
                                         double ball_y,
                                         bool positive,
                                         std::vector<AudioCommand>& audio_out) {
    const std::int32_t dir = (hit_player_id == 0) ? -1 : 1;
    const double spawn_x = (dir == 1) ? 18.0 : 234.0;
    if (positive) {
        constexpr std::array<WeightedEntry, 6> kPanicMissPositive{{
            {0, 3},   // Barrier
            {1, 30},  // Recover1
            {2, 2},   // Recover3
            {3, 3},   // Quick
            {4, 3},   // Long
            {5, 1},   // MachineGun
        }};
        spawn_item_with_pattern(
            spawn_x, ball_y, pick_weighted(kPanicMissPositive, rng_), 1, dir, &audio_out);
        return;
    }

    for (int k = 0; k < 3; ++k) {
        const std::int32_t pat = (k * 2 + 2) + rng_.next_int(2);
        spawn_item_with_pattern(
            spawn_x, ball_y, pick_weighted(kNegativeWeights, rng_), pat, dir, &audio_out);
    }
}

void VsSession::apply_falling_item_effect(std::int32_t player_id,
                                          PaddleState& p,
                                          std::int32_t item_id,
                                          const Localization& localization,
                                          std::vector<AudioCommand>& audio_out) {
    const double center_x = (player_id == 0) ? (p.x + 6.0) : (p.x + 6.0);
    const double sx = static_cast<double>(world_to_screen_x(center_x, p.y));
    const double sy = static_cast<double>(world_to_screen_y(center_x, p.y));
    const TextColor log_color = (player_id == 0) ? TextColor::Cyan : TextColor::Magenta;
    const std::int32_t popup_font = (player_id == 0) ? 1 : 2;

    switch (item_id) {
        case 0:
            activate_gauge(p, GaugeKind::Barrier);
            spawn_text_effect(upper_effects_, sx, sy, "BARRIER", popup_font, 0.07, rng_);
            log_localized(TextKey::LogItemBarrier, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemBarrier));
            break;
        case 1:
            add_paddle_life(p, 1, audio_out);
            spawn_text_effect(upper_effects_, sx, sy, "+1", popup_font, 0.07, rng_);
            log_localized(TextKey::LogItemRecover1, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemRecover1));
            break;
        case 2:
            add_paddle_life(p, 3, audio_out);
            spawn_text_effect(upper_effects_, sx, sy, "+3", popup_font, 0.07, rng_);
            log_localized(TextKey::LogItemRecover3, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemRecover3));
            break;
        case 3:
            p.speed = std::clamp(p.speed + 0.2, 0.2, 10.0);
            spawn_text_effect(upper_effects_, sx, sy, "SPEED UP", popup_font, 0.07, rng_);
            spawn_clock_effect(
                upper_effects_,
                static_cast<double>(world_to_screen_x(center_x, 66.0)),
                static_cast<double>(world_to_screen_y(center_x, 66.0)),
                1);
            log_localized(TextKey::LogItemQuick, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemQuick));
            break;
        case 4:
            p.segments = std::clamp<std::int32_t>(p.segments + 1, 0, 12);
            spawn_text_effect(upper_effects_, sx, sy, "LONG", popup_font, 0.07, rng_);
            log_localized(TextKey::LogItemLong, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemLong));
            break;
        case 5:
            activate_gauge(p, GaugeKind::MachineGun);
            spawn_text_effect(upper_effects_, sx, sy, "MACHINE GUN", popup_font, 0.07, rng_);
            log_localized(TextKey::LogItemMachineGun, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemMachineGun));
            break;
        case 6:
            add_paddle_life(p, -10, audio_out);
            spawn_text_effect(upper_effects_, sx, sy, "GAME OVER", 2, 0.07, rng_);
            log_localized(TextKey::LogItemDeath, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemDeath));
            break;
        case 7:
            add_paddle_life(p, -1, audio_out);
            spawn_text_effect(upper_effects_, sx, sy, "-1", 2, 0.07, rng_);
            log_localized(TextKey::LogItemDamage1, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemDamage1));
            break;
        case 8:
            add_paddle_life(p, -3, audio_out);
            spawn_text_effect(upper_effects_, sx, sy, "-3", 2, 0.07, rng_);
            log_localized(TextKey::LogItemDamage3, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemDamage3));
            break;
        case 9:
            p.speed = std::clamp(p.speed - 0.2, 0.2, 10.0);
            spawn_text_effect(upper_effects_, sx, sy, "SPEED DOWN", 2, 0.07, rng_);
            spawn_clock_effect(
                upper_effects_,
                static_cast<double>(world_to_screen_x(center_x, 66.0)),
                static_cast<double>(world_to_screen_y(center_x, 66.0)),
                0);
            log_localized(TextKey::LogItemSlow, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemSlow));
            break;
        case 10:
            p.segments = std::clamp<std::int32_t>(p.segments - 1, 0, 12);
            spawn_text_effect(upper_effects_, sx, sy, "SHORT", 2, 0.07, rng_);
            log_localized(TextKey::LogItemShort, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemShort));
            break;
        case 11:
            activate_gauge(p, GaugeKind::Blind);
            spawn_text_effect(upper_effects_, sx, sy, "BALLOON", 2, 0.07, rng_);
            log_localized(TextKey::LogItemBlind, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemBlind));
            break;
        case 12:
            activate_gauge(p, GaugeKind::Switch);
            spawn_text_effect(upper_effects_, sx, sy, "SWITCH", 2, 0.07, rng_);
            log_localized(TextKey::LogItemSwitch, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemSwitch));
            break;
        case 13:
            activate_gauge(p, GaugeKind::Stop);
            spawn_text_effect(upper_effects_, sx, sy, "STOP", 2, 0.07, rng_);
            log_localized(TextKey::LogItemStop, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemStop));
            break;
        case 14:
            activate_gauge(p, GaugeKind::Lock);
            spawn_text_effect(upper_effects_, sx, sy, "LOCK", 2, 0.07, rng_);
            log_localized(TextKey::LogItemLock, localization, log_color);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemLock));
            break;
        default:
            break;
    }
}

void advance_vs_item(FallingItem& item, int ticks, int random_y) noexcept {
    const auto previous_tick = item.tick;
    item.tick += ticks;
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
            item.vy = 40.0 * d * (item_sine(item.tick) - item_sine(previous_tick));
            break;
        case 3:
            item.vx = 0.9 * d;
            item.vy = -40.0 * d * (item_sine(item.tick) - item_sine(previous_tick));
            break;
        case 4:
            item.vx = 1.3 * d;
            item.vy = 35.0 * d * (item_sine(item.tick) - item_sine(previous_tick));
            break;
        case 5:
            item.vx = 1.3 * d;
            item.vy = -35.0 * d * (item_sine(item.tick) - item_sine(previous_tick));
            break;
        case 6:
            item.vx = 1.8 * d;
            item.vy = 55.0 * d * (item_sine(item.tick) - item_sine(previous_tick));
            break;
        case 7:
            item.vx = 1.8 * d;
            item.vy = -55.0 * d * (item_sine(item.tick) - item_sine(previous_tick));
            break;
        case 8:
            item.vx = 1.3 * d;
            item.vy = static_cast<double>(random_y);
            break;
        case 10:
            item.vx = 0.2 * d;
            item.vy = 0.0;
            break;
        case 11:
        default:
            break;
    }

    item.x += item.vx * ticks;
    if (item.move_pattern >= 2 && item.move_pattern <= 7) {
        item.y += item.vy;
    } else {
        item.y += item.vy * ticks;
    }
}

void VsSession::tick_falling_items(const Localization& localization,
                                   std::vector<AudioCommand>& audio_out) {
    for (std::size_t i = items_.size(); i > 0U; --i) {
        FallingItem& item = items_[i - 1U];
        if (!item.alive) {
            items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i - 1U));
            continue;
        }

        const int random_y = item.move_pattern == 8 ? rng_.next_int(3) - 1 : 0;
        advance_vs_item(item, 1, random_y);

        auto handle_player_item = [&](std::int32_t player_id, PaddleState& p) -> bool {
            const TextColor log_color = (player_id == 0) ? TextColor::Cyan : TextColor::Magenta;
            if (p.contains_item_y(item.y)) {
                if (p.sight.visible) {
                    item.vx = polar_vx(p.sight.angle, 6.0);
                    item.vy = polar_vy(p.sight.angle, 6.0);
                    item.dir = (item.vx < 0.0) ? -1 : 1;
                    item.move_pattern = 11;
                    p.sight.visible = false;
                    log_localized(TextKey::LogItemReflected, localization, log_color);
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Sight));
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::Reflection));
                    return true;
                }

                apply_falling_item_effect(player_id, p, item.item_id, localization, audio_out);
                item.alive = false;
                return true;
            }

            if (item.y + 6.0 > 12.0 && item.y - 6.0 < 120.0 &&
                p.is_gauge_active(GaugeKind::Barrier)) {
                item.vx = (player_id == 0) ? -6.0 : 6.0;
                item.vy = 0.0;
                item.dir = (player_id == 0) ? -1 : 1;
                item.move_pattern = 11;
                log_localized(TextKey::LogItemReflected, localization, log_color);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Barrier));
                return true;
            }
            return false;
        };

        if (item.vx > 0.0 && item.x + 6.0 > 240.0 && item.x - 6.0 < 246.0) {
            if (handle_player_item(0, p1_) && !item.alive) {
                items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i - 1U));
                continue;
            }
        } else if (item.vx < 0.0 && item.x + 6.0 > 6.0 && item.x - 6.0 < 12.0) {
            if (handle_player_item(1, p2_) && !item.alive) {
                items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i - 1U));
                continue;
            }
        }

        if (item.x < -100.0 || item.x > 352.0 || item.y < -200.0 || item.y > 332.0) {
            items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(i - 1U));
        }
    }
}

void VsSession::on_slider_ball_hit(Ball& ball,
                                     std::int32_t face,
                                     std::int32_t slider_player,
                                     const Localization& localization,
                                     std::vector<AudioCommand>& audio_out) {
    reflect_velocity(ball.vx, ball.vy, face);
    if (std::abs(ball.vx) > 1e-12 && std::abs(ball.vy / ball.vx) > 2.0) {
        ball.vx *= 3.0;
        ball.vy *= 0.25;
    }
    cancel_ball_smash(ball);
    ball.endless_timer = 0;

    PaddleState& p = (slider_player == 0) ? p1_ : p2_;
    if (p.contains_ball_y(ball.y)) {
        if (p.sight.visible) {
            set_ball_smash(ball);
            const double spd = std::hypot(ball.vx, ball.vy);
            ball.vx = polar_vx(p.sight.angle, spd);
            ball.vy = polar_vy(p.sight.angle, spd);
            p.sight.visible = false;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Sight));
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Smash));
        } else {
            ball.vy += p.vy * 0.4;
        }
        return;
    }

    set_ball_speed(ball, ball.base_speed);
    const TextColor log_color = (slider_player == 0) ? TextColor::Cyan : TextColor::Magenta;

    if (p.is_gauge_active(GaugeKind::Barrier)) {
        ball.vx *= 1.1;
        ensure_min_ball_speed(ball, 2.0 * ball.base_speed);
        set_ball_smash(ball);
        log_localized(TextKey::LogBarrierReflect, localization, log_color);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Barrier));
        return;
    }

    if (vs_ball_can_damage(ball, slider_player)) {
        add_paddle_life(p, -1, audio_out);
        const double impact_x = (slider_player == 0) ? kP1BarX : kP2WallX;
        const double sx = static_cast<double>(world_to_screen_x(impact_x, ball.y));
        const double sy = static_cast<double>(world_to_screen_y(impact_x, ball.y));
        spawn_radial_spark_burst(upper_effects_, sx, sy, 13, 14.0, 8, 12);
        spawn_text_effect(
            upper_effects_, sx, sy, "-1", (slider_player == 0) ? 1 : 2, 0.07, rng_);
        log_localized(TextKey::LogOneDamage, localization, log_color);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
        if (rule_ == VsRule::Panic) {
            spawn_panic_slider_items(slider_player, ball.y, false, audio_out);
        }
    } else {
        const double sx = static_cast<double>(world_to_screen_x(ball.x, ball.y));
        const double sy = static_cast<double>(world_to_screen_y(ball.x, ball.y));
        spawn_radial_star1_burst(upper_effects_, sx, sy, 13, 10.0, 0, 12);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Miss));
        if (rule_ == VsRule::Panic) {
            spawn_panic_slider_items(slider_player, ball.y, true, audio_out);
        }
    }

    ball.vx *= 1.1;
    ensure_min_ball_speed(ball, 2.0 * ball.base_speed);
}

void VsSession::on_tile_hit_by_ball(FieldTile& tile,
                                     Ball& ball,
                                     std::int32_t face,
                                     const Localization& localization,
                                     std::vector<AudioCommand>& audio_out) {
    if (tile.stack.empty()) {
        return;
    }

    Block& b = tile.stack[0];
    if (b.kind == BlockKind::ItemBox) {
        if (rule_ == VsRule::Survival) {
            reflect_velocity(ball.vx, ball.vy, face);
            cancel_ball_smash(ball);
            return;
        }
        const std::int32_t drop_dir = (ball.vx < 0.0) ? 1 : -1;
        reflect_velocity(ball.vx, ball.vy, face);
        if (ball.is_smash()) {
            cancel_ball_smash(ball);
            b.alive = false;
            spawn_block_break_stars(tile.local_effects, tile.col, tile.row, b.z, rng_);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Poko));
            spawn_item_box_drops(drop_dir, audio_out);
            prune_dead_blocks(tile);
        } else {
            b.vz = 8.0;
        }
        return;
    }

    if (b.z != 0.0) {
        reflect_velocity(ball.vx, ball.vy, face);
        cancel_ball_smash(ball);
        return;
    }

    switch (b.kind) {
        case BlockKind::Wall:
        case BlockKind::WallRyman:
            if (std::abs(ball.vx) < 0.6 && ball.x < 204.0 && ball.x > 48.0) {
                ball.vx *= 10.0;
                set_ball_speed(ball, ball.base_speed);
            }
            reflect_velocity(ball.vx, ball.vy, face);
            if (b.kind == BlockKind::WallRyman && b.ryman_drop_y == 0.0 && ball.is_smash()) {
                b.ryman_drop_ay = (rng_.next_int(60) == 0) ? -0.2 : 0.25;
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Damage1));
            }
            break;

        case BlockKind::Slider:
            on_slider_ball_hit(ball, face, b.slider_player, localization, audio_out);
            break;

        default:
            reflect_velocity(ball.vx, ball.vy, face);
            cancel_ball_smash(ball);
            break;
    }
}

void advance_vs_ball_speed(Ball& ball) noexcept {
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

    ball.base_speed += 0.00003;
}

void VsSession::tick_balls_and_bullets(const Localization& localization,
                                       std::vector<AudioCommand>& audio_out) {
    for (Ball& ball : balls_) {
        if (!ball.alive) {
            continue;
        }
        ball.prev_x = ball.x;
        ball.prev_y = ball.y;
        ball.x += ball.vx;
        ball.y += ball.vy;

        advance_vs_ball_speed(ball);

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

        const bool owner_serving =
            (ball.owner == 0) ? (p1_.serve_timer > 0) : (p2_.serve_timer > 0);
        if (!owner_serving) {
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
                localization,
                audio_out);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Hit1));
        }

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
            bu.alive = false;
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Bullet));
        } else if (bu.x < 0.0 || bu.x > 252.0 || bu.y < 0.0 || bu.y > 132.0) {
            bu.alive = false;
        }
    }

    // Ball vs Ball elastic collision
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

    // Bullet vs Ball elastic collision (essential for GUN mode pushing heavy balls!)
    for (Bullet& bu : bullets_) {
        if (!bu.alive) {
            continue;
        }
        for (Ball& ball : balls_) {
            if (!ball.alive) {
                continue;
            }
            if (collide_spheres(bu.x,
                                bu.y,
                                bu.vx,
                                bu.vy,
                                bu.mass,
                                bu.radius,
                                ball.x,
                                ball.y,
                                ball.vx,
                                ball.vy,
                                ball.mass,
                                ball.radius)) {
                bu.alive = false;
                ball.endless_timer = 0;
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Bullet));
                break;
            }
        }
    }

    bullets_.erase(std::remove_if(bullets_.begin(),
                                  bullets_.end(),
                                  [](const Bullet& b) { return !b.alive; }),
                   bullets_.end());
}

}  // namespace smashset
