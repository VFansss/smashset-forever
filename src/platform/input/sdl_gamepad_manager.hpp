#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <cstddef>

#include "core/types.hpp"

namespace smashset::platform {

/// Cross-platform SDL3 two-player Gamepad hot-plug and polling manager (PC / WASM / Android).
class SdlGamepadManager {
public:
    static constexpr std::size_t kMaxPlayers = 2;
    static constexpr int kAxisDeadzone = 16000;

    /// Initializes the SDL gamepad subsystem and attaches any already-connected controllers.
    bool init();

    /// Closes all open SDL_Gamepad handles safely.
    void shutdown() noexcept;

    /// Processes SDL_EVENT_GAMEPAD_ADDED and SDL_EVENT_GAMEPAD_REMOVED hot-plug events.
    void handle_event(const SDL_Event& event);

    /// Samples connected P1/P2 controllers into semantic PlayerPadInput structures.
    void poll(std::array<PlayerPadInput, kMaxPlayers>& out) const noexcept;

    [[nodiscard]] std::size_t connected_count() const noexcept;

private:
    void attach(SDL_JoystickID id);
    void detach(SDL_JoystickID id) noexcept;

    std::array<SDL_Gamepad*, kMaxPlayers> gamepads_{nullptr, nullptr};
};

}  // namespace smashset::platform
