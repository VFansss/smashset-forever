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
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool action = false;  // Button 0 (Confirm / Aim Sight)
    bool cancel = false;  // Button 1 (Cancel / Back / Pause)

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
