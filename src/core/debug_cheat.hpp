#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "core/input.hpp"

namespace smashset {

/// Default keyboard activation sequence: typing "smashdebug" (DirectInput scancodes).
inline constexpr std::array<std::uint8_t, 10> kDefaultDebugCheatSequence{{
    dik::kS,
    dik::kM,
    dik::kA,
    dik::kS,
    dik::kH,
    dik::kD,
    dik::kE,
    dik::kB,
    dik::kU,
    dik::kG,
}};

/// Cheat keyboard sequence: typing "smashitem" preserves equipped Key Item charges.
inline constexpr std::array<std::uint8_t, 9> kInfiniteItemsCheatSequence{{
    dik::kS,
    dik::kM,
    dik::kA,
    dik::kS,
    dik::kH,
    dik::kI,
    dik::kT,
    dik::kE,
    dik::kM,
}};

/// Recognizes an activation input token sequence (keyboard on PC or future platform sequences).
class DebugCheatDetector {
public:
    DebugCheatDetector();
    explicit DebugCheatDetector(std::span<const std::uint8_t> sequence);

    void reset() noexcept;

    /// Feeds one platform-neutral input token and returns true when the full sequence matches.
    [[nodiscard]] bool feed_token(std::uint8_t token) noexcept;

    /// Feeds newly pressed keyboard scancodes from KeyStateTracker in deterministic scancode order.
    [[nodiscard]] bool feed_keyboard(const KeyStateTracker& keys) noexcept;

    [[nodiscard]] std::size_t progress() const noexcept { return matched_; }
    [[nodiscard]] std::size_t sequence_length() const noexcept { return sequence_.size(); }

private:
    std::vector<std::uint8_t> sequence_;
    std::vector<std::size_t> lps_;
    std::size_t matched_ = 0;
};

}  // namespace smashset
