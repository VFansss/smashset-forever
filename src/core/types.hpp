#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

namespace smashset {

struct Color32 {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;

    bool operator==(const Color32&) const = default;
};

static_assert(sizeof(Color32) == 4, "Color32 must remain tightly packed RGBA8888.");

struct Rect {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t w = 0;
    std::int32_t h = 0;

    bool operator==(const Rect&) const = default;
};

struct PlayerPadInput {
    bool connected = false;
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool action = false;       // A / Cross / Y (Confirm / Aim Sight / Equip in KeyItem)
    bool cancel = false;       // B / Circle (Back / Cancel / Pause)
    bool pause = false;        // START (Confirm in menus, Pause/Resume in gameplay, Save in KeyItem)
    bool hotbar_prev = false;  // LB / L1 (Previous Key Item hotbar slot 1-8)
    bool hotbar_next = false;  // RB / R1 (Next Key Item hotbar slot 1-8)
    bool hotbar_use = false;   // X / Square / RT (Use active slot in Trial, Equip in KeyItem)
    bool lang_toggle = false;  // BACK / Select (Live EN/JA toggle, equivalent to F2)

    // Direct Key Item chords (Android touch controls): while one group is held, the next
    // direction press uses that group's slot (Down/Right/Up/Left = 1-4 or 5-8, counterclockwise from
    // the bottom) instead of moving.
    bool item_group_low = false;   // touch "1-4" button: slots 1-4
    bool item_group_high = false;  // touch "5-8" button: slots 5-8
    /// True when this pad picks Key Items with the chords above (no LB/RB hotbar cursor).
    bool chord_items = false;

    bool operator==(const PlayerPadInput&) const = default;
};

struct InputState {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool smash = false;
    bool confirm = false;
    bool cancel = false;
    bool quit_requested = false;
    std::array<bool, 256> keys{};
    std::array<PlayerPadInput, 2> pads{};
    bool mouse_left = false;
    bool mouse_right = false;
    std::uint32_t measured_fps = 60;
};

template <typename T>
class Result {
public:
    static Result<T> success(T value) {
        return Result<T>(std::move(value));
    }

    static Result<T> failure(std::string message) {
        return Result<T>(Error{std::move(message)});
    }

    [[nodiscard]] bool ok() const noexcept {
        return std::holds_alternative<T>(storage_);
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return ok();
    }

    [[nodiscard]] T& value() & {
        return std::get<T>(storage_);
    }

    [[nodiscard]] const T& value() const& {
        return std::get<T>(storage_);
    }

    [[nodiscard]] T&& value() && {
        return std::get<T>(std::move(storage_));
    }

    [[nodiscard]] const std::string& error() const& {
        return std::get<Error>(storage_).message;
    }

private:
    struct Error {
        std::string message;
    };

    explicit Result(T value) : storage_(std::move(value)) {}
    explicit Result(Error error) : storage_(std::move(error)) {}

    std::variant<T, Error> storage_;
};

}  // namespace smashset
