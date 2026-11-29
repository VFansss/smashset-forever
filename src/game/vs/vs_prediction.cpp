#include "game/vs/vs_prediction.hpp"

#include <algorithm>
#include <cmath>

#include "game/vs/vs_session.hpp"

namespace smashset {

namespace {
constexpr int kItemLookahead = 76;
}  // namespace

bool vs_velocity_towards_player(double vx, int player) noexcept {
    return player == 0 ? vx > 0.0 : vx < 0.0;
}

bool vs_ball_can_damage(const Ball& ball, int player) noexcept {
    return ball.owner == 1 - player || ball.owner == 3;
}

std::optional<VsArrival> predict_vs_ball(const VsSession& match, Ball ball, int player,
                                         int horizon, int bounce_budget) noexcept {
    if (!vs_velocity_towards_player(ball.vx, player)) {
        return std::nullopt;
    }
    // Follow a single ball over the current field. Interactions that change the field
    // or involve another moving object are picked up on the next observation.
    for (int tick = 1; tick <= horizon; ++tick) {
        const auto hit = match.trace_tiles(ball.x, ball.y, ball.vx, ball.vy, ball.radius);
        ball.x += ball.vx;
        ball.y += ball.vy;
        advance_vs_ball_speed(ball);
        ball.smash_timer = std::max(0, ball.smash_timer - 1);
        if (hit) {
            if (hit->kind == BlockKind::Slider) {
                if (hit->slider_player == player) {
                    return VsArrival{hit->y, tick};
                }
                return std::nullopt;
            }
            if (bounce_budget == 0 || !hit->vertical_normal) {
                return std::nullopt;
            }
            --bounce_budget;
            ball.x = hit->x;
            ball.y = hit->y;
            ball.vy = -ball.vy;
            if (hit->kind != BlockKind::Wall && hit->kind != BlockKind::WallRyman) {
                ball.smash_timer = 0;
            }
        }
        if (ball.y < -1.0 || ball.y > 133.0 || ball.x < 0.0 || ball.x > 252.0) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

std::optional<VsItemArrival> predict_vs_item(FallingItem item, int player) noexcept {
    if (!item.alive) {
        return std::nullopt;
    }
    const double x = item.x;
    advance_vs_item(item, 1);
    if (!vs_velocity_towards_player(item.vx, player)) {
        return std::nullopt;
    }
    const double entry = player == 0 ? 234.0 : 18.0;
    const int ticks = std::max(1, static_cast<int>(std::floor((entry - x) / item.vx)) + 1);
    if (ticks > kItemLookahead) {
        return std::nullopt;
    }
    advance_vs_item(item, ticks - 1);
    if (item.x <= (player == 0 ? 234.0 : 0.0) ||
        item.x >= (player == 0 ? 252.0 : 18.0)) {
        return std::nullopt;
    }
    return VsItemArrival{{item.y, ticks}, item.is_negative_item()};
}

}  // namespace smashset
