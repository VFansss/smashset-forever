#include "core/debug_cheat.hpp"

namespace smashset {

namespace {

[[nodiscard]] std::vector<std::size_t> build_lps(const std::vector<std::uint8_t>& pattern) {
    std::vector<std::size_t> lps(pattern.size(), 0U);
    std::size_t len = 0;
    for (std::size_t i = 1; i < pattern.size();) {
        if (pattern[i] == pattern[len]) {
            lps[i] = ++len;
            ++i;
        } else if (len != 0U) {
            len = lps[len - 1U];
        } else {
            lps[i] = 0U;
            ++i;
        }
    }
    return lps;
}

[[nodiscard]] constexpr bool is_ignored_modifier_scancode(std::uint8_t scancode) noexcept {
    return KeyStateTracker::is_masked_scancode(scancode) || scancode == dik::kLShift ||
           scancode == dik::kRShift || scancode == dik::kLControl ||
           scancode == dik::kRControl || scancode == dik::kLAlt || scancode == dik::kRAlt;
}

}  // namespace

DebugCheatDetector::DebugCheatDetector()
    : DebugCheatDetector(std::span<const std::uint8_t>(kDefaultDebugCheatSequence)) {}

DebugCheatDetector::DebugCheatDetector(std::span<const std::uint8_t> sequence)
    : sequence_(sequence.begin(), sequence.end()), lps_(build_lps(sequence_)) {}

void DebugCheatDetector::reset() noexcept {
    matched_ = 0;
}

bool DebugCheatDetector::feed_token(std::uint8_t token) noexcept {
    if (sequence_.empty()) {
        return false;
    }

    while (matched_ > 0U && token != sequence_[matched_]) {
        matched_ = lps_[matched_ - 1U];
    }
    if (token == sequence_[matched_]) {
        ++matched_;
        if (matched_ >= sequence_.size()) {
            matched_ = 0U;
            return true;
        }
    }
    return false;
}

bool DebugCheatDetector::feed_keyboard(const KeyStateTracker& keys) noexcept {
    bool triggered = false;
    for (std::size_t sc = 0; sc < kKeyboardKeyCount; ++sc) {
        const auto code = static_cast<std::uint8_t>(sc);
        if (is_ignored_modifier_scancode(code)) {
            continue;
        }
        if (keys.just_pressed(code)) {
            if (feed_token(code)) {
                triggered = true;
            }
        }
    }
    return triggered;
}

}  // namespace smashset
