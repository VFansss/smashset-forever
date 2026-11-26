#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace smashset {

inline constexpr std::size_t kKeyboardKeyCount = 256;

/// 4-state digital button phase matching SmashSet's CInput state machine.
enum class KeyPhase : std::uint8_t {
    Up = 0,
    Held = 1,
    JustPressed = 2,
    JustReleased = 3,
};

/// Tracks 256 scancodes through Up / JustPressed / Held / JustReleased with hold counters.
class KeyStateTracker {
public:
    KeyStateTracker() = default;

    void reset() noexcept;
    void update(std::span<const bool, kKeyboardKeyCount> raw_pressed) noexcept;

    [[nodiscard]] KeyPhase phase(std::uint8_t scancode) const noexcept;
    [[nodiscard]] bool is_down(std::uint8_t scancode) const noexcept;
    [[nodiscard]] bool just_pressed(std::uint8_t scancode) const noexcept;
    [[nodiscard]] bool just_released(std::uint8_t scancode) const noexcept;
    [[nodiscard]] std::uint32_t hold_frames(std::uint8_t scancode) const noexcept;

    /// Returns true for DirectInput scancodes masked out by SmashSet (CapsLock, Kana, Kanji, LWin).
    [[nodiscard]] static constexpr bool is_masked_scancode(std::uint8_t scancode) noexcept {
        return scancode == 0x3AU || scancode == 0x70U || scancode == 0x94U || scancode == 0xDBU;
    }

private:
    std::array<KeyPhase, kKeyboardKeyCount> phases_{};
    std::array<std::uint32_t, kKeyboardKeyCount> hold_frames_{};
};

}  // namespace smashset
