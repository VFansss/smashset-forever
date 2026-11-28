#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace smashset {

inline constexpr std::size_t kKeyboardKeyCount = 256;

/// Verified DirectInput DIK_* scancode constants used by SmashSet.exe.
namespace dik {

inline constexpr std::uint8_t kEscape = 0x01U;
inline constexpr std::uint8_t k1 = 0x02U;
inline constexpr std::uint8_t k2 = 0x03U;
inline constexpr std::uint8_t k3 = 0x04U;
inline constexpr std::uint8_t k4 = 0x05U;
inline constexpr std::uint8_t k5 = 0x06U;
inline constexpr std::uint8_t k6 = 0x07U;
inline constexpr std::uint8_t k7 = 0x08U;
inline constexpr std::uint8_t k8 = 0x09U;
inline constexpr std::uint8_t k9 = 0x0AU;
inline constexpr std::uint8_t k0 = 0x0BU;
inline constexpr std::uint8_t kMinus = 0x0CU;
inline constexpr std::uint8_t kEquals = 0x0DU;
inline constexpr std::uint8_t kBackspace = 0x0EU;
inline constexpr std::uint8_t kTab = 0x0FU;
inline constexpr std::uint8_t kQ = 0x10U;
inline constexpr std::uint8_t kW = 0x11U;
inline constexpr std::uint8_t kE = 0x12U;
inline constexpr std::uint8_t kR = 0x13U;
inline constexpr std::uint8_t kT = 0x14U;
inline constexpr std::uint8_t kY = 0x15U;
inline constexpr std::uint8_t kU = 0x16U;
inline constexpr std::uint8_t kI = 0x17U;
inline constexpr std::uint8_t kO = 0x18U;
inline constexpr std::uint8_t kP = 0x19U;
inline constexpr std::uint8_t kLBracket = 0x1AU;
inline constexpr std::uint8_t kRBracket = 0x1BU;
inline constexpr std::uint8_t kReturn = 0x1CU;
inline constexpr std::uint8_t kLControl = 0x1DU;
inline constexpr std::uint8_t kA = 0x1EU;
inline constexpr std::uint8_t kS = 0x1FU;
inline constexpr std::uint8_t kD = 0x20U;
inline constexpr std::uint8_t kF = 0x21U;
inline constexpr std::uint8_t kG = 0x22U;
inline constexpr std::uint8_t kH = 0x23U;
inline constexpr std::uint8_t kJ = 0x24U;
inline constexpr std::uint8_t kK = 0x25U;
inline constexpr std::uint8_t kL = 0x26U;
inline constexpr std::uint8_t kSemicolon = 0x27U;
inline constexpr std::uint8_t kApostrophe = 0x28U;
inline constexpr std::uint8_t kGrave = 0x29U;
inline constexpr std::uint8_t kLShift = 0x2AU;
inline constexpr std::uint8_t kBackslash = 0x2BU;
inline constexpr std::uint8_t kZ = 0x2CU;
inline constexpr std::uint8_t kX = 0x2DU;
inline constexpr std::uint8_t kC = 0x2EU;
inline constexpr std::uint8_t kV = 0x2FU;
inline constexpr std::uint8_t kB = 0x30U;
inline constexpr std::uint8_t kN = 0x31U;
inline constexpr std::uint8_t kM = 0x32U;
inline constexpr std::uint8_t kComma = 0x33U;
inline constexpr std::uint8_t kPeriod = 0x34U;
inline constexpr std::uint8_t kSlash = 0x35U;
inline constexpr std::uint8_t kRShift = 0x36U;
inline constexpr std::uint8_t kMultiply = 0x37U;
inline constexpr std::uint8_t kLAlt = 0x38U;
inline constexpr std::uint8_t kSpace = 0x39U;
inline constexpr std::uint8_t kCapital = 0x3AU;
inline constexpr std::uint8_t kF1 = 0x3BU;
inline constexpr std::uint8_t kF2 = 0x3CU;
inline constexpr std::uint8_t kF3 = 0x3DU;
inline constexpr std::uint8_t kF4 = 0x3EU;
inline constexpr std::uint8_t kF5 = 0x3FU;
inline constexpr std::uint8_t kF6 = 0x40U;
inline constexpr std::uint8_t kF7 = 0x41U;
inline constexpr std::uint8_t kF8 = 0x42U;
inline constexpr std::uint8_t kF9 = 0x43U;
inline constexpr std::uint8_t kF10 = 0x44U;
inline constexpr std::uint8_t kNumpad7 = 0x47U;
inline constexpr std::uint8_t kNumpad8 = 0x48U;
inline constexpr std::uint8_t kNumpad9 = 0x49U;
inline constexpr std::uint8_t kSubtract = 0x4AU;
inline constexpr std::uint8_t kNumpad4 = 0x4BU;
inline constexpr std::uint8_t kNumpad5 = 0x4CU;
inline constexpr std::uint8_t kNumpad6 = 0x4DU;
inline constexpr std::uint8_t kAdd = 0x4EU;
inline constexpr std::uint8_t kNumpad1 = 0x4FU;
inline constexpr std::uint8_t kNumpad2 = 0x50U;
inline constexpr std::uint8_t kNumpad3 = 0x51U;
inline constexpr std::uint8_t kNumpad0 = 0x52U;
inline constexpr std::uint8_t kDecimal = 0x53U;
inline constexpr std::uint8_t kF11 = 0x57U;
inline constexpr std::uint8_t kF12 = 0x58U;
inline constexpr std::uint8_t kKana = 0x70U;
inline constexpr std::uint8_t kKanji = 0x94U;
inline constexpr std::uint8_t kNumpadEnter = 0x9CU;
inline constexpr std::uint8_t kRControl = 0x9DU;
inline constexpr std::uint8_t kDivide = 0xB5U;
inline constexpr std::uint8_t kRAlt = 0xB8U;
inline constexpr std::uint8_t kHome = 0xC7U;
inline constexpr std::uint8_t kUp = 0xC8U;
inline constexpr std::uint8_t kPageUp = 0xC9U;
inline constexpr std::uint8_t kLeft = 0xCBU;
inline constexpr std::uint8_t kRight = 0xCDU;
inline constexpr std::uint8_t kEnd = 0xCFU;
inline constexpr std::uint8_t kDown = 0xD0U;
inline constexpr std::uint8_t kPageDown = 0xD1U;
inline constexpr std::uint8_t kInsert = 0xD2U;
inline constexpr std::uint8_t kDelete = 0xD3U;
inline constexpr std::uint8_t kLWin = 0xDBU;

}  // namespace dik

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

    /// Copy where `to` also reports the state of `from` whenever `from` is active and `to` is not
    /// (e.g. BACKSPACE acting as ESC on Web/Android).
    [[nodiscard]] KeyStateTracker with_alias(std::uint8_t from, std::uint8_t to) const noexcept;

    /// Returns true for DirectInput scancodes masked out by SmashSet (CapsLock, Kana, Kanji, LWin).
    [[nodiscard]] static constexpr bool is_masked_scancode(std::uint8_t scancode) noexcept {
        return scancode == dik::kCapital || scancode == dik::kKana || scancode == dik::kKanji ||
               scancode == dik::kLWin;
    }

private:
    std::array<KeyPhase, kKeyboardKeyCount> phases_{};
    std::array<std::uint32_t, kKeyboardKeyCount> hold_frames_{};
};

}  // namespace smashset
