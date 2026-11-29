#pragma once

#include <optional>

#include "game/trial/trial_types.hpp"

namespace smashset {

class VsSession;

struct VsTileContact {
    double x;
    double y;
    bool vertical_normal;
    BlockKind kind;
    int slider_player;
};

void advance_vs_item(FallingItem& item, int ticks, int random_y = 0) noexcept;

struct VsArrival {
    double y;
    int ticks;
};

struct VsItemArrival {
    VsArrival arrival;
    bool harmful;
};

[[nodiscard]] bool vs_velocity_towards_player(double vx, int player) noexcept;
[[nodiscard]] bool vs_ball_can_damage(const Ball& ball, int player) noexcept;
[[nodiscard]] std::optional<VsArrival> predict_vs_ball(const VsSession& match, Ball ball,
                                                      int player, int horizon,
                                                      bool predict_bounces) noexcept;
[[nodiscard]] std::optional<VsItemArrival> predict_vs_item(FallingItem item, int player) noexcept;

void advance_vs_ball_speed(Ball& ball) noexcept;

}  // namespace smashset
