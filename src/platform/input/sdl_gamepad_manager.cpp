#include "platform/input/sdl_gamepad_manager.hpp"

#include <iostream>

namespace smashset::platform {
namespace {

/// Face button that carries `label` on this controller (SDL reports positions; labels differ between
/// Xbox-, Nintendo- and PlayStation-style pads). Falls back to the Xbox position when the label is unknown.
[[nodiscard]] SDL_GamepadButton face_button_with_label(SDL_Gamepad* gp,
                                                       SDL_GamepadButtonLabel label,
                                                       SDL_GamepadButton xbox_position) noexcept {
    for (const SDL_GamepadButton button : {SDL_GAMEPAD_BUTTON_SOUTH,
                                           SDL_GAMEPAD_BUTTON_EAST,
                                           SDL_GAMEPAD_BUTTON_WEST,
                                           SDL_GAMEPAD_BUTTON_NORTH}) {
        if (SDL_GetGamepadButtonLabel(gp, button) == label) {
            return button;
        }
    }
    return xbox_position;
}

}  // namespace

bool SdlGamepadManager::init() {
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL gamepad unavailable (%s); continuing with keyboard.", SDL_GetError());
        return false;
    }

    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (ids != nullptr) {
        for (int i = 0; i < count; ++i) {
            attach(ids[i]);
        }
        SDL_free(ids);
    }
    return true;
}

void SdlGamepadManager::shutdown() noexcept {
    for (SDL_Gamepad*& slot : gamepads_) {
        if (slot != nullptr) {
            SDL_CloseGamepad(slot);
            slot = nullptr;
        }
    }
}

void SdlGamepadManager::handle_event(const SDL_Event& event) {
    if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
        attach(event.gdevice.which);
    } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
        detach(event.gdevice.which);
    }
}

void SdlGamepadManager::poll(std::array<PlayerPadInput, kMaxPlayers>& out) const noexcept {
    for (std::size_t i = 0; i < kMaxPlayers; ++i) {
        PlayerPadInput& pad = out[i];
        pad = PlayerPadInput{};
        SDL_Gamepad* gp = gamepads_[i];
        if (gp == nullptr) {
            continue;
        }

        pad.connected = true;
        const Sint16 lx = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTX);
        const Sint16 ly = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTY);
        const Sint16 rt = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);

        pad.up = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_UP) || (ly < -kAxisDeadzone);
        pad.down = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_DOWN) || (ly > kAxisDeadzone);
        pad.left = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_LEFT) || (lx < -kAxisDeadzone);
        pad.right =
            SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || (lx > kAxisDeadzone);
        if (layout_ == PadLayout::Android) {
            const auto held = [gp](SDL_GamepadButtonLabel label, SDL_GamepadButton fallback) {
                return SDL_GetGamepadButton(gp, face_button_with_label(gp, label, fallback));
            };
            pad.action = held(SDL_GAMEPAD_BUTTON_LABEL_B, SDL_GAMEPAD_BUTTON_EAST);
            pad.cancel = held(SDL_GAMEPAD_BUTTON_LABEL_A, SDL_GAMEPAD_BUTTON_SOUTH);
            pad.item_group_low = held(SDL_GAMEPAD_BUTTON_LABEL_X, SDL_GAMEPAD_BUTTON_WEST);
            pad.item_group_high = held(SDL_GAMEPAD_BUTTON_LABEL_Y, SDL_GAMEPAD_BUTTON_NORTH);
            pad.chord_items = true;
            pad.pause = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_START);
            pad.lang_toggle = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_BACK);
            continue;
        }

        pad.action = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_SOUTH) ||
                     SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_NORTH);
        pad.cancel = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_EAST);
        pad.pause = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_START);
        pad.hotbar_prev = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
        pad.hotbar_next = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        pad.hotbar_use =
            SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_WEST) || (rt > kAxisDeadzone);
        pad.lang_toggle = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_BACK);
    }
}

std::size_t SdlGamepadManager::connected_count() const noexcept {
    std::size_t count = 0;
    for (const SDL_Gamepad* gp : gamepads_) {
        if (gp != nullptr) {
            ++count;
        }
    }
    return count;
}

void SdlGamepadManager::attach(SDL_JoystickID id) {
    for (SDL_Gamepad* existing : gamepads_) {
        if (existing != nullptr && SDL_GetGamepadID(existing) == id) {
            return;
        }
    }
    for (std::size_t i = 0; i < gamepads_.size(); ++i) {
        if (gamepads_[i] == nullptr) {
            SDL_Gamepad* opened = SDL_OpenGamepad(id);
            if (opened != nullptr) {
                gamepads_[i] = opened;
                const char* gp_name = SDL_GetGamepadName(opened);
                std::cout << "[smashset] Gamepad P" << (i + 1U)
                          << " connected: " << (gp_name != nullptr ? gp_name : "<unnamed>")
                          << '\n';
            }
            return;
        }
    }
}

void SdlGamepadManager::detach(SDL_JoystickID id) noexcept {
    for (std::size_t i = 0; i < gamepads_.size(); ++i) {
        if (gamepads_[i] != nullptr && SDL_GetGamepadID(gamepads_[i]) == id) {
            SDL_CloseGamepad(gamepads_[i]);
            gamepads_[i] = nullptr;
            std::cout << "[smashset] Gamepad P" << (i + 1U) << " disconnected.\n";
            return;
        }
    }
}

}  // namespace smashset::platform
