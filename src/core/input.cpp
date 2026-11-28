#include "core/input.hpp"

namespace smashset {

namespace {

void advance_key_phase(KeyPhase& phase, bool pressed, std::uint32_t& hold_frames) noexcept {
    ++hold_frames;
    if (pressed) {
        if (phase == KeyPhase::JustPressed) {
            phase = KeyPhase::Held;
        } else if (phase == KeyPhase::Up || phase == KeyPhase::JustReleased) {
            phase = KeyPhase::JustPressed;
            hold_frames = 0;
        }
    } else {
        if (phase == KeyPhase::JustReleased) {
            phase = KeyPhase::Up;
        } else if (phase == KeyPhase::Held || phase == KeyPhase::JustPressed) {
            phase = KeyPhase::JustReleased;
        }
    }
}

}  // namespace

void KeyStateTracker::reset() noexcept {
    phases_.fill(KeyPhase::Up);
    hold_frames_.fill(0U);
}

void KeyStateTracker::update(std::span<const bool, kKeyboardKeyCount> raw_pressed) noexcept {
    for (std::size_t i = 0; i < kKeyboardKeyCount; ++i) {
        const auto scancode = static_cast<std::uint8_t>(i);
        const bool effective_pressed = !is_masked_scancode(scancode) && raw_pressed[i];
        advance_key_phase(phases_[i], effective_pressed, hold_frames_[i]);
    }
}

KeyPhase KeyStateTracker::phase(std::uint8_t scancode) const noexcept {
    return phases_[scancode];
}

bool KeyStateTracker::is_down(std::uint8_t scancode) const noexcept {
    const KeyPhase p = phases_[scancode];
    return p == KeyPhase::Held || p == KeyPhase::JustPressed;
}

bool KeyStateTracker::just_pressed(std::uint8_t scancode) const noexcept {
    return phases_[scancode] == KeyPhase::JustPressed;
}

bool KeyStateTracker::just_released(std::uint8_t scancode) const noexcept {
    return phases_[scancode] == KeyPhase::JustReleased;
}

std::uint32_t KeyStateTracker::hold_frames(std::uint8_t scancode) const noexcept {
    return hold_frames_[scancode];
}

}  // namespace smashset
