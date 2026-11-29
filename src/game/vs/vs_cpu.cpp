#include "game/vs/vs_cpu.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>

#include "game/vs/vs_session.hpp"

namespace smashset {
namespace {

constexpr double kMiddleY = 66.0;
constexpr double kShotSpeed = 8.5;

struct Profile {
    double average;
    double variation;
    int observation_interval;
    int defense_horizon;
    double tracking_error;
};

constexpr std::array<Profile, 3> kProfiles{{
    {0.37, 0.23, 16, 18, 28.0},
    {0.54, 0.17, 11, 34, 21.0},
    {0.88, 0.07, 2, 100, 3.0},
}};

const PaddleState& paddle(const VsSession& match, int player) noexcept {
    return player == 0 ? match.p1_paddle() : match.p2_paddle();
}

struct BallPlan {
    std::optional<VsArrival> defend;
    std::optional<VsArrival> attack;
};

BallPlan forecast_balls(const VsSession& match, int player, int horizon,
                        int bounce_budget) noexcept {
    BallPlan plan;
    for (const Ball& ball : match.balls()) {
        if (!ball.alive) {
            continue;
        }
        if (const auto arrival = predict_vs_ball(match, ball, player, horizon, bounce_budget)) {
            auto& target = vs_ball_can_damage(ball, player) ? plan.defend : plan.attack;
            if (!target || arrival->ticks < target->ticks) {
                target = arrival;
            }
        }
    }
    return plan;
}

double paddle_min_y(const PaddleState& bar) noexcept { return 12.0 + bar.half_length(); }
double paddle_max_y(const PaddleState& bar) noexcept { return 120.0 - bar.half_length(); }

double choose_position(const VsSession& match, int player, double preferred,
                       const std::optional<VsArrival>& guard, double skill) noexcept {
    const auto& bar = paddle(match, player);
    const double low = paddle_min_y(bar);
    const double high = paddle_max_y(bar);
    constexpr int kPositions = 24;
    std::array<double, kPositions + 1> scores{};
    for (int i = 0; i <= kPositions; ++i) {
        const double target = std::lerp(low, high, static_cast<double>(i) / kPositions);
        scores[i] = 0.03 * std::abs(target - preferred) + 0.02 * std::abs(target - bar.y);
        if (guard) {
            const double error = std::abs(target - guard->y);
            scores[i] += error * (0.14 + 1.0 / (1.0 + 0.08 * guard->ticks));
        }
    }
    for (const auto& item : match.items()) {
        const auto contact = predict_vs_item(item, player);
        if (!contact) {
            continue;
        }
        const auto [item_y, ticks] = contact->arrival;
        for (int i = 0; i <= kPositions; ++i) {
            const double target = std::lerp(low, high, static_cast<double>(i) / kPositions);
            // Score the position the paddle will hold while the item passes the catch zone.
            const double clearance = bar.half_length() + 6.0;
            const bool crosses_late = contact->harmful && ticks <= 20 &&
                std::abs(bar.y - item_y) >= clearance &&
                (target - item_y) * (bar.y - item_y) < 0.0;
            if (crosses_late || std::abs(target - item_y) < clearance + 4.0 * skill) {
                const double weight = contact->harmful ? 15.0 : -3.0;
                scores[i] += weight / (1.0 + 0.09 * ticks);
            }
        }
    }
    // Mirrored positions can differ by floating-point rounding alone.
    int best = 0;
    for (int i = 1; i <= kPositions; ++i) {
        if (scores[i] < scores[best] - 1e-9) {
            best = i;
        }
    }
    return std::lerp(low, high, static_cast<double>(best) / kPositions);
}

double aim_angle(int player, double forward, double dy) noexcept {
    const double offset = std::clamp(std::atan2(dy, forward), -0.375 * kPi, 0.375 * kPi);
    return player == 0 ? kSightP1CenterAngle - offset : kSightP2CenterAngle + offset;
}

VsPaddleCommands aim(const PaddleState& bar, int player, double angle) noexcept {
    const double error = angle - bar.sight.angle;
    if (std::abs(error) < kSightStepRad * 0.55) {
        return {};
    }
    const bool up = player == 0 ? error > 0.0 : error < 0.0;
    return {up, !up, false};
}

VsPaddleCommands move(const PaddleState& bar, double target) noexcept {
    const double error = target - bar.y - bar.vy / 0.4;
    return {error < -0.9, error > 0.9, false};
}

struct GunPlan {
    double angle;
    double y;
    double score;
};

bool clear_shot(const VsSession& match, double x, double y,
                double dx, double dy, double target_radius) noexcept {
    const double length = std::hypot(dx, dy);
    const double reach = std::max(0.0, length - target_radius);
    if (reach <= 0.0) {
        return true;
    }
    return !match.trace_tiles(x, y, dx * reach / length, dy * reach / length, Bullet{}.radius);
}

std::optional<GunPlan> plan_gun(const VsSession& match, int player, double skill) noexcept {
    const auto& bar = paddle(match, player);
    const double direction = player == 0 ? -1.0 : 1.0;
    const double muzzle = bar.x + (player == 0 ? -3.0 : 15.0);
    std::optional<GunPlan> best;
    for (const Ball& ball : match.balls()) {
        const bool offensive = vs_ball_can_damage(ball, 1 - player);
        if (!ball.alive || (!offensive && !vs_velocity_towards_player(ball.vx, player))) {
            continue;
        }
        const double t = std::hypot(ball.x - muzzle, ball.y - bar.y) / kShotSpeed;
        const double x = ball.x + ball.vx * t * skill;
        const double y = ball.y + ball.vy * t * skill;
        const double forward = direction * (x - muzzle);
        if (forward < 3.0) {
            continue;
        }
        for (double offset : {0.0, -12.0, 12.0, -24.0, 24.0}) {
            const double position = std::clamp(bar.y + offset, paddle_min_y(bar), paddle_max_y(bar));
            const double dy = y - position;
            if (std::abs(dy) > forward * 2.2 ||
                !clear_shot(match, muzzle, position, x - muzzle, dy, ball.radius)) {
                continue;
            }
            const double score = (offensive ? 0.0 : 15.0) + 0.07 * forward +
                                 0.5 * std::abs(position - bar.y) + 0.12 * std::abs(dy);
            if (!best || score < best->score) {
                best = GunPlan{aim_angle(player, forward, dy), position, score};
            }
        }
    }
    return best;
}

VsCpuIntent choose_intent(const VsSession& match, int player, double skill,
                         double position_error, int defense_horizon, int bounce_budget,
                         bool gun_ready) noexcept {
    const auto& bar = paddle(match, player);
    const auto& opponent = paddle(match, 1 - player);
    const double open_y = opponent.y < kMiddleY ? 105.0 : 27.0;
    const double smash_angle = aim_angle(player, 140.0, open_y - bar.y);
    const bool blinded = bar.is_gauge_active(GaugeKind::Blind);
    if (bar.serve_timer > 0) {
        return {std::nullopt, smash_angle, false};
    }

    const auto balls = forecast_balls(match, player, defense_horizon, bounce_budget);
    auto guard = bar.is_gauge_active(GaugeKind::Barrier) ? std::nullopt : balls.defend;
    const bool urgent = guard && guard->ticks <= 22 + 12 * skill;
    const bool can_toggle = !bar.is_gauge_active(GaugeKind::Lock);

    if (!blinded && bar.is_gauge_active(GaugeKind::MachineGun) && !urgent && gun_ready) {
        if (const auto shot = plan_gun(match, player, skill)) {
            if (std::abs(shot->y - bar.y) < 4.0) {
                if (bar.sight.visible) {
                    return {std::nullopt, shot->angle + position_error * 0.006, false};
                }
                if (can_toggle) {
                    return {std::nullopt, std::nullopt, true};
                }
            } else if (!bar.sight.visible) {
                return {shot->y, std::nullopt, false};
            }
        }
    } else if (!blinded && match.rule() != VsRule::Survival &&
               !bar.is_gauge_active(GaugeKind::MachineGun)) {
        const auto contact = guard ? guard : balls.attack;
        if (contact && contact->ticks <= 24 && contact->ticks >= 3 &&
            std::abs(contact->y - bar.y) < bar.half_length() * (0.40 + skill * 0.34)) {
            if (bar.sight.visible) {
                return {std::nullopt, smash_angle, false};
            }
            if (can_toggle && contact->ticks >= 7) {
                return {std::nullopt, std::nullopt, true};
            }
        }
    }

    if (bar.sight.visible) {
        return {std::nullopt, std::nullopt, can_toggle};
    }
    const double preferred = guard ? guard->y : (balls.attack ? balls.attack->y : kMiddleY);
    const double biased_target = (guard || balls.attack || blinded)
        ? preferred + position_error
        : preferred;
    if (guard) {
        guard->y = biased_target;
    }
    const double target = blinded || (guard && guard->ticks <= 12) || match.items().empty()
        ? biased_target
        : choose_position(match, player, biased_target, guard, skill);
    return {std::clamp(target, paddle_min_y(bar), paddle_max_y(bar)), std::nullopt, false};
}

}  // namespace

void VsCpu::reset(VsDifficulty difficulty, std::uint32_t seed) noexcept {
    rng_ = TrialRng(seed ^ 0x43505531U);
    difficulty_ = difficulty;
    ticks_ = 0;
    next_read_ = 0;
    form_ = static_cast<double>(rng_.next_sym(100)) / 100.0;
    next_form_ = form_;
    tracking_bias_ = form_;
    intent_ = {};
    reverse_input_ = false;
    gun_burst_ticks_ = 0;
    gun_ready_at_ = 0;
}

VsPaddleCommands VsCpu::decide(const VsSession& match, int player) noexcept {
    ++ticks_;

    const auto& bar = paddle(match, player);
    if (bar.sight.visible && bar.serve_timer == 0 &&
        bar.is_gauge_active(GaugeKind::MachineGun)) {
        ++gun_burst_ticks_;
    } else {
        gun_burst_ticks_ = 0;
    }
    if (ticks_ % 300 == 0) {
        next_form_ = static_cast<double>(rng_.next_sym(100)) / 100.0;
    }
    form_ += (next_form_ - form_) * 0.008;
    if (ticks_ % 48 == 0) {
        tracking_bias_ = static_cast<double>(rng_.next_sym(100)) / 100.0;
    }

    if (ticks_ >= next_read_) {
        const auto profile = kProfiles[static_cast<std::size_t>(difficulty_)];
        // At 60 Hz, fatigue starts after 40 seconds of play and caps two minutes later.
        const int active_ticks = std::max(0, ticks_ - 180);
        const double fatigue = std::clamp((active_ticks - 2400) / 7200.0, 0.0, 1.0) * 0.09;
        const double skill = std::clamp(profile.average + form_ * profile.variation - fatigue,
                                        0.10, 0.97);
        const bool blinded = bar.is_gauge_active(GaugeKind::Blind);
        const bool switched = bar.is_gauge_active(GaugeKind::Switch);
        const int handicap_delay = (blinded ? 20 : 0) + (switched ? 8 : 0);
        const int horizon = blinded ? 14 : profile.defense_horizon;
        next_read_ = ticks_ + profile.observation_interval +
                     static_cast<int>(10.0 * (1.0 - skill)) + handicap_delay;
        const double error_scale = profile.tracking_error + (blinded ? 18.0 : 0.0) +
                                   (switched ? 6.0 : 0.0);
        const double error = tracking_bias_ * error_scale * (1.5 - skill);
        const auto burst_limit = 28 + static_cast<int>(skill * 40.0);
        if (ticks_ >= gun_ready_at_ && gun_burst_ticks_ >= burst_limit) {
            gun_ready_at_ = ticks_ + 12 + static_cast<int>((1.0 - skill) * 24.0);
        }
        int bounce_budget = 0;
        if (!blinded && difficulty_ == VsDifficulty::Normal) {
            bounce_budget = 1;
        } else if (!blinded && difficulty_ == VsDifficulty::Hard) {
            bounce_budget = horizon;
        }
        intent_ = choose_intent(match, player, skill, error, horizon, bounce_budget,
                                ticks_ >= gun_ready_at_);
        reverse_input_ = switched;
    }

    // Hold the goal until the next observation, but steer towards it every tick.
    VsPaddleCommands commands;
    if (intent_.aim_angle && (bar.sight.visible || bar.serve_timer > 0)) {
        commands = aim(bar, player, *intent_.aim_angle);
    } else if (intent_.move_y && !bar.sight.visible && bar.serve_timer == 0) {
        commands = move(bar, *intent_.move_y);
    }
    commands.action_pressed = std::exchange(intent_.toggle_sight, false);
    if (reverse_input_) {
        std::swap(commands.up, commands.down);
    }
    return commands;
}

}  // namespace smashset
