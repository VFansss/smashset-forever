#include <array>
#include <cstdint>

#include "core/input.hpp"
#include "test_harness.hpp"

TEST_CASE("KeyStateTracker follows 4-state lifecycle and resets hold frames on press") {
    smashset::KeyStateTracker tracker;
    std::array<bool, smashset::kKeyboardKeyCount> raw{};
    constexpr std::uint8_t kSpace = 0x39U;

    CHECK(tracker.phase(kSpace) == smashset::KeyPhase::Up);
    CHECK(!tracker.is_down(kSpace));

    // Frame 1: released -> JustPressed, hold_frames resets to 0
    tracker.update(raw);
    CHECK(tracker.phase(kSpace) == smashset::KeyPhase::Up);
    CHECK(tracker.hold_frames(kSpace) == 1U);

    raw[kSpace] = true;
    tracker.update(raw);
    CHECK(tracker.phase(kSpace) == smashset::KeyPhase::JustPressed);
    CHECK(tracker.just_pressed(kSpace));
    CHECK(tracker.is_down(kSpace));
    CHECK(tracker.hold_frames(kSpace) == 0U);

    // Frame 2: JustPressed -> Held, hold_frames becomes 1
    tracker.update(raw);
    CHECK(tracker.phase(kSpace) == smashset::KeyPhase::Held);
    CHECK(!tracker.just_pressed(kSpace));
    CHECK(tracker.is_down(kSpace));
    CHECK(tracker.hold_frames(kSpace) == 1U);

    // Frame 3: still held -> Held, hold_frames becomes 2
    tracker.update(raw);
    CHECK(tracker.phase(kSpace) == smashset::KeyPhase::Held);
    CHECK(tracker.hold_frames(kSpace) == 2U);

    // Frame 4: released -> JustReleased
    raw[kSpace] = false;
    tracker.update(raw);
    CHECK(tracker.phase(kSpace) == smashset::KeyPhase::JustReleased);
    CHECK(tracker.just_released(kSpace));
    CHECK(!tracker.is_down(kSpace));
    CHECK(tracker.hold_frames(kSpace) == 3U);

    // Frame 5: still released -> Up
    tracker.update(raw);
    CHECK(tracker.phase(kSpace) == smashset::KeyPhase::Up);
    CHECK(!tracker.just_released(kSpace));

    // Rapid re-press directly from JustReleased -> JustPressed resets hold_frames again
    raw[kSpace] = true;
    tracker.update(raw);
    CHECK(tracker.phase(kSpace) == smashset::KeyPhase::JustPressed);
    raw[kSpace] = false;
    tracker.update(raw);
    CHECK(tracker.phase(kSpace) == smashset::KeyPhase::JustReleased);
    raw[kSpace] = true;
    tracker.update(raw);
    CHECK(tracker.phase(kSpace) == smashset::KeyPhase::JustPressed);
    CHECK(tracker.hold_frames(kSpace) == 0U);
}

TEST_CASE("KeyStateTracker::with_alias mirrors BACKSPACE onto ESC only when ESC is idle") {
    smashset::KeyStateTracker tracker;
    std::array<bool, smashset::kKeyboardKeyCount> raw{};
    raw[smashset::dik::kBackspace] = true;
    tracker.update(raw);
    const auto aliased = tracker.with_alias(smashset::dik::kBackspace, smashset::dik::kEscape);
    CHECK(aliased.just_pressed(smashset::dik::kEscape));
    CHECK(aliased.just_pressed(smashset::dik::kBackspace));
    CHECK(!tracker.just_pressed(smashset::dik::kEscape));

    raw[smashset::dik::kBackspace] = false;
    tracker.update(raw);
    tracker.update(raw);
    const auto idle = tracker.with_alias(smashset::dik::kBackspace, smashset::dik::kEscape);
    CHECK(idle.phase(smashset::dik::kEscape) == smashset::KeyPhase::Up);
}

TEST_CASE("KeyStateTracker masks CapsLock, Kana, Kanji, and LWin scancodes") {
    smashset::KeyStateTracker tracker;
    std::array<bool, smashset::kKeyboardKeyCount> raw{};
    constexpr std::array<std::uint8_t, 4> kMasked{0x3AU, 0x70U, 0x94U, 0xDBU};

    for (const std::uint8_t code : kMasked) {
        raw[code] = true;
    }
    tracker.update(raw);

    for (const std::uint8_t code : kMasked) {
        CHECK(smashset::KeyStateTracker::is_masked_scancode(code));
        CHECK(tracker.phase(code) == smashset::KeyPhase::Up);
        CHECK(!tracker.is_down(code));
    }
}
