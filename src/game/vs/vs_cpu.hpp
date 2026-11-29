#pragma once

#include <cstdint>
#include <optional>

#include "game/trial/trial_types.hpp"

namespace smashset {

class VsSession;

enum class VsDifficulty : std::uint8_t { Easy, Normal, Hard };

struct VsPaddleCommands {
    bool up = false;
    bool down = false;
    bool action_pressed = false;
};

struct VsCpuIntent {
    std::optional<double> move_y;
    std::optional<double> aim_angle;
    bool toggle_sight = false;
};

class VsCpu {
public:
    void reset(VsDifficulty difficulty, std::uint32_t seed) noexcept;
    [[nodiscard]] VsPaddleCommands decide(const VsSession& match, int player) noexcept;

private:
    TrialRng rng_{1U};
    VsDifficulty difficulty_ = VsDifficulty::Normal;
    int ticks_ = 0;
    int next_read_ = 0;
    int gun_burst_ticks_ = 0;
    int gun_ready_at_ = 0;
    double form_ = 0.0;
    double next_form_ = 0.0;
    double tracking_bias_ = 0.0;
    VsCpuIntent intent_;
    bool reverse_input_ = false;
};

}  // namespace smashset
