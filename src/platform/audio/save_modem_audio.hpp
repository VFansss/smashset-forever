#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include <SDL3/SDL.h>

#include "core/save_transfer.hpp"

namespace smashset::platform {

class SaveModemAudio {
public:
    enum class State { Idle, Sending, Listening, Received, Failed };

    bool send(const SaveTransferManager::Payload& payload, SaveAudioBand band);
    bool listen();
    void cancel();
    void update();
    [[nodiscard]] State state() const noexcept { return state_; }
    [[nodiscard]] const std::string& message() const noexcept { return message_; }
    [[nodiscard]] std::optional<int> microphone_db() const noexcept { return microphone_db_; }
    [[nodiscard]] bool signal_locked() const noexcept {
        return receiver_ && receiver_->synchronized();
    }
    [[nodiscard]] const std::optional<SaveTransferManager::Payload>& received() const noexcept {
        return received_;
    }

private:
    bool open(SDL_AudioDeviceID device, State state);
    bool fail(std::string message);

    std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)> stream_{
        nullptr, SDL_DestroyAudioStream};
    std::optional<SaveModemReceiver> receiver_;
    std::optional<SaveTransferManager::Payload> received_;
    std::vector<float> outgoing_;
    std::optional<int> microphone_db_;
    bool heard_input_ = false;
    std::uint64_t deadline_ = 0;
    State state_ = State::Idle;
    std::string message_;
};

}  // namespace smashset::platform
