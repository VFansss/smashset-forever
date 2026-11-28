#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace smashset {

inline constexpr std::int32_t kFieldCols = 21;
inline constexpr std::int32_t kFieldRows = 11;
inline constexpr double kTileSize = 12.0;
inline constexpr double kInvSqrt5 = 0.44721359549995793;
inline constexpr double kPi = 3.14159265358979323846;

inline constexpr double kP1BarX = 240.0;
inline constexpr double kP1SightAnchorX = 240.0;
inline constexpr double kP2WallX = 12.0;

inline constexpr double kSightP1CenterAngle = 1.5 * kPi;
inline constexpr double kSightP1MinAngle = 1.125 * kPi;
inline constexpr double kSightP1MaxAngle = 1.875 * kPi;
inline constexpr double kSightStepRad = 0.04;

inline constexpr std::int32_t kTrialTargetStagesDefault = 30;
inline constexpr std::int32_t kTrialEndlessTargetStages = 123456789;
inline constexpr std::int32_t kNormalStageTimeLimitFrames = 4500;
inline constexpr std::int32_t kBossStageTimeLimitFrames = 10800;

enum class SinglePlayMode : std::uint8_t {
    Trial = 0,
    Speed = 1,
    Panic = 2,
    Gun = 3,
};

[[nodiscard]] constexpr double initial_ball_speed_for_mode(SinglePlayMode mode) noexcept {
    switch (mode) {
        case SinglePlayMode::Speed: return 5.5;
        case SinglePlayMode::Panic: return 2.5;
        case SinglePlayMode::Gun: return 1.0;
        case SinglePlayMode::Trial:
        default: return 1.5;
    }
}

[[nodiscard]] constexpr std::int32_t default_target_stages_for_mode(SinglePlayMode mode) noexcept {
    switch (mode) {
        case SinglePlayMode::Speed:
        case SinglePlayMode::Panic: return 20;
        case SinglePlayMode::Gun:
        case SinglePlayMode::Trial:
        default: return kTrialTargetStagesDefault;
    }
}

[[nodiscard]] constexpr std::int32_t normal_stage_time_limit_for_mode(
    SinglePlayMode mode) noexcept {
    switch (mode) {
        case SinglePlayMode::Speed:
        case SinglePlayMode::Panic: return 1440;
        case SinglePlayMode::Gun: return 720;
        case SinglePlayMode::Trial:
        default: return kNormalStageTimeLimitFrames;
    }
}

[[nodiscard]] constexpr std::int32_t boss_stage_time_limit_for_mode(
    SinglePlayMode mode,
    std::int32_t stage) noexcept {
    return (mode == SinglePlayMode::Gun && stage == 30) ? 2700 : kBossStageTimeLimitFrames;
}

[[nodiscard]] constexpr std::int32_t world_to_screen_x(double x, double y) noexcept {
    return static_cast<std::int32_t>(2.0 * x - y + 134.0);
}

[[nodiscard]] constexpr std::int32_t world_to_screen_y(double x, double y) noexcept {
    return static_cast<std::int32_t>(x + 2.0 * y - 18.0);
}

[[nodiscard]] inline double polar_vx(double angle_rad, double speed) noexcept {
    return std::sin(angle_rad) * speed;
}

[[nodiscard]] inline double polar_vy(double angle_rad, double speed) noexcept {
    return -std::cos(angle_rad) * speed;
}

/// Deterministic Xorshift32 PRNG matching the engine's replay-safe randomness.
class TrialRng {
public:
    explicit constexpr TrialRng(std::uint32_t seed = 0x534D5348U) noexcept
        : state_(seed == 0U ? 0x534D5348U : seed) {}

    [[nodiscard]] constexpr std::uint32_t next_u32() noexcept {
        std::uint32_t x = state_;
        x ^= x << 13U;
        x ^= x >> 17U;
        x ^= x << 5U;
        state_ = x;
        return x;
    }

    [[nodiscard]] constexpr std::int32_t next_int(std::int32_t mod) noexcept {
        if (mod <= 1) {
            return 0;
        }
        return static_cast<std::int32_t>(next_u32() % static_cast<std::uint32_t>(mod));
    }

    /// Inclusive symmetric integer range [-range, +range].
    [[nodiscard]] constexpr std::int32_t next_sym(std::int32_t range) noexcept {
        if (range <= 0) {
            return 0;
        }
        const std::int32_t span = range * 2 + 1;
        return next_int(span) - range;
    }

    [[nodiscard]] constexpr std::uint32_t state() const noexcept { return state_; }

private:
    std::uint32_t state_ = 0x534D5348U;
};

enum class EffectKind : std::uint8_t {
    Star1 = 1,
    Star2 = 2,
    Star3 = 3,
    Spark = 4,
    Text = 5,
    Clock = 6,
    Cursor = 7,
    ReadyGo = 8,
    Ryman = 10,
};

struct VisualEffect {
    EffectKind kind = EffectKind::Star1;
    double x = 320.0;
    double y = 240.0;
    double vx = 0.0;
    double vy = 0.0;
    double gravity = 0.0;
    std::int32_t tick = 0;
    std::int32_t duration = 12;
    std::int32_t variant = 0;  // Color row 0..8, clock_mode 0/1, cursor_mode 0/1, font_id 1..4
    bool passed_floor = false;
    std::string text;
};

using EffectList = std::vector<VisualEffect>;

enum class BlockKind : std::uint8_t {
    Normal = 1,
    Hard = 2,
    Bomb = 3,
    PlusItem = 4,
    MinusItem = 5,
    Goki = 6,
    Wall = 7,
    WallRyman = 8,
    Slider = 9,
    Marble = 10,
    ItemBox = 11,
};

struct Block {
    BlockKind kind = BlockKind::Normal;
    std::int32_t variant_id = 0;
    bool alive = true;
    bool no_stack_above = false;
    std::int32_t height_units = 1;
    double z = 0.0;
    double vz = 0.0;
    std::int32_t hp_index = 0;
    std::int32_t max_hp = 1;
    std::int32_t fuse_timer = -1;
    bool bomb_sfx_alt = false;
    std::int32_t anim_frame = 0;
    std::int32_t anim_tick = 0;
    std::int32_t anim_delay = 0;
    std::int32_t frame_count = 1;
    std::int32_t bob_phase = 0;
    std::int32_t slider_player = -1;  // 0 = P1, 1 = P2/unlinked wall
    double ryman_drop_y = 0.0;
    double ryman_drop_vy = 0.0;
    double ryman_drop_ay = 0.0;
    bool is_gun_boss_marble = false;

    [[nodiscard]] double top_z() const noexcept {
        return static_cast<double>(height_units * 12) + z;
    }

    [[nodiscard]] bool is_breakable_count() const noexcept {
        return kind == BlockKind::Normal || kind == BlockKind::Hard || kind == BlockKind::Bomb ||
               kind == BlockKind::Goki || kind == BlockKind::Marble;
    }
};

struct FloorTile {
    bool is_life_tile = false;
    std::int32_t life_player = -1;  // 0 = P1, 1 = P2
    std::int32_t variant_id = 0;
    bool burned = false;
    std::int32_t prev_lit = -1;
};

struct FieldTile {
    std::int32_t col = 0;
    std::int32_t row = 0;
    FloorTile floor;
    std::vector<Block> stack;
    EffectList local_effects;
};

struct Ball {
    double x = 234.0;
    double y = 66.0;
    double prev_x = 234.0;
    double prev_y = 66.0;
    double vx = 0.0;
    double vy = 0.0;
    double base_speed = 1.5;
    double smash_max_speed = 5.0;
    double radius = 9.0 * kInvSqrt5 + 1.0;
    double mass = 1.0;
    double base_mass = 1.0;
    std::int32_t owner = 3;  // 3 = Hazard to P1, 0 = P1 friendly (2ndBall)
    bool is_big = false;
    std::int32_t smash_timer = 0;
    std::int32_t endless_timer = 0;
    bool alive = true;

    [[nodiscard]] bool is_smash() const noexcept { return smash_timer > 0; }
};

struct Bullet {
    double x = 237.0;
    double y = 66.0;
    double prev_x = 237.0;
    double prev_y = 66.0;
    double vx = 0.0;
    double vy = 0.0;
    double base_speed = 8.0;
    double radius = 4.0 * kInvSqrt5;
    double mass = 1.0;
    bool alive = true;
};

enum class GaugeKind : std::uint8_t {
    Barrier = 0,
    MachineGun = 1,
    Blind = 2,
    Switch = 3,
    Stop = 4,
    Lock = 5,
};

inline constexpr std::size_t kGaugeCount = 6;
inline constexpr std::array<std::int32_t, kGaugeCount> kGaugeMaxDurations{{
    1440,  // Barrier (24s)
    480,   // MachineGun (8s)
    660,   // Blind (11s)
    480,   // Switch (8s)
    240,   // Stop (4s)
    600,   // Lock (10s)
}};

struct StatusGauge {
    std::int32_t remaining = 0;
    std::int32_t max_duration = 1;
};

struct BlindState {
    double x = 352.0;
    double y = -100.0;
    double vx = 0.0;
    double vy = 0.0;
};

struct SightState {
    bool visible = false;
    double angle = kSightP1CenterAngle;
    double anchor_x = kP1SightAnchorX;
};

struct PaddleState {
    double x = kP1BarX;
    double y = 66.0;
    double vy = 0.0;
    double speed = 0.7;
    std::int32_t segments = 6;
    std::int32_t life = 5;
    std::int32_t serve_timer = 180;
    std::int32_t mg_fire_tick = 0;
    std::int32_t pinch_anim_tick = 0;
    std::array<StatusGauge, kGaugeCount> gauges{{
        StatusGauge{0, 1440},
        StatusGauge{0, 480},
        StatusGauge{0, 660},
        StatusGauge{0, 480},
        StatusGauge{0, 240},
        StatusGauge{0, 600},
    }};
    std::vector<GaugeKind> active_gauge_order;
    BlindState blind;
    SightState sight;

    [[nodiscard]] double half_length() const noexcept {
        return static_cast<double>(segments * 2 + 4);
    }

    [[nodiscard]] bool is_gauge_active(GaugeKind kind) const noexcept {
        return gauges[static_cast<std::size_t>(kind)].remaining > 0;
    }

    [[nodiscard]] bool contains_ball_y(double ball_y) const noexcept {
        const double half = half_length();
        return (y - half - 4.0 < ball_y) && (ball_y < y + half);
    }

    [[nodiscard]] bool contains_item_y(double item_y) const noexcept {
        const double half = half_length();
        return (item_y + 6.0 > y - half) && (item_y - 6.0 < y + half);
    }
};

struct FallingItem {
    std::int32_t item_id = 0;  // 0..14 normal items, 15..44 = KeyItem index + 15
    std::int32_t hidden_flag_slot = -1;
    double x = 0.0;
    double y = 0.0;
    double vx = 0.0;
    double vy = 0.0;
    std::int32_t move_pattern = 0;
    std::int32_t dir = 1;
    std::int32_t tick = 0;
    bool alive = true;

    [[nodiscard]] bool is_key_item() const noexcept { return item_id >= 15; }
    [[nodiscard]] bool is_negative_item() const noexcept { return item_id >= 6 && item_id <= 14; }
};

enum class EnemyKind : std::uint8_t {
    BigEye1 = 0,
    BigEye2,
    BigEye3,
    BigEye4,
    SmallEye,
    Ryman1,
    Ryman2,
    Ryman3,
    Ryman4,
    UFO1,
    UFO2,
    Gray1,
    Gray2,
    Goki,
};

[[nodiscard]] constexpr bool is_boss_counter_enemy(EnemyKind kind) noexcept {
    switch (kind) {
        case EnemyKind::BigEye1:
        case EnemyKind::BigEye2:
        case EnemyKind::BigEye3:
        case EnemyKind::BigEye4:
        case EnemyKind::Ryman1:
        case EnemyKind::Ryman2:
        case EnemyKind::Ryman3:
        case EnemyKind::UFO1:
        case EnemyKind::UFO2:
        case EnemyKind::Gray1:
        case EnemyKind::Gray2:
            return true;
        case EnemyKind::SmallEye:
        case EnemyKind::Ryman4:
        case EnemyKind::Goki:
            return false;
    }
    return false;
}

struct EnemyEntity {
    EnemyKind kind = EnemyKind::BigEye1;
    std::int32_t type_id = 6;  // 3=Goki, 4=Ryman4, 5=SmallEye, 6=BigEye, 7=Ryman, 8=UFO, 9=Gray
    std::int32_t team = 3;
    bool alive = true;
    double x = 66.0;
    double y = 66.0;
    double prev_x = 66.0;
    double prev_y = 66.0;
    double vx = 0.0;
    double vy = 0.0;
    double mass = 3.0;
    double target_speed = 0.6;
    double radius = 25.0 * kInvSqrt5;
    std::int32_t hp = 10;
    std::int32_t reward_id = -1;
    std::int32_t timer = 0;
    std::int32_t period = 150;
    std::int32_t burst_traj = 2;
    std::int32_t last_boss_count = 3;
    std::int32_t anim_frame = 0;
    std::int32_t anim_tick = 0;
    bool killed_by_bomb = false;
};

enum class TrialPhase : std::uint8_t {
    Playing = 0,
    GameOver = 2,
    GameClear = 4,
    PausedAbort = 5,
};

struct TrialHud {
    std::int32_t stage = 1;
    std::int32_t prev_stage = 1;
    std::int32_t score = 0;
    std::int32_t prev_score = 0;
    std::int32_t speed = 1500;
    std::int32_t prev_speed = 1500;
    std::array<std::int32_t, 3> flash_timers{0, 0, 0};

    void update(std::int32_t cur_stage, std::int32_t cur_score, double max_ball_speed) noexcept {
        if (cur_stage != prev_stage) {
            flash_timers[0] = 20;
        }
        if (cur_score != prev_score) {
            flash_timers[1] = 20;
        }
        for (std::int32_t& t : flash_timers) {
            if (t > 0) {
                --t;
            }
        }
        stage = cur_stage;
        prev_stage = cur_stage;
        score = cur_score;
        prev_score = cur_score;
        const auto cur_speed = static_cast<std::int32_t>(max_ball_speed * 1000.0);
        speed = cur_speed;
        prev_speed = cur_speed;
    }
};

}  // namespace smashset
