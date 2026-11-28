#include "platform/audio/save_modem_audio.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace smashset::platform {

bool SaveModemAudio::open(SDL_AudioDeviceID device, State state) {
    cancel();
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        return fail("Audio is unavailable: " + std::string(SDL_GetError()));
    }
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 1, kSaveModemSampleRate};
    stream_.reset(SDL_OpenAudioDeviceStream(device, &spec, nullptr, nullptr));
    if (!stream_) {
        SDL_Log("Memory Card audio open failed on %s: %s",
                SDL_GetCurrentAudioDriver(), SDL_GetError());
        if (state == State::Listening) {
            int count = 0;
            auto* devices = SDL_GetAudioRecordingDevices(&count);
            if (devices != nullptr && count == 0) {
                SDL_free(devices);
                return fail("No microphone detected by this system.");
            }
            SDL_free(devices);
            return fail("Cannot open the microphone. Check access and input device.");
        }
        return fail("Audio output unavailable.");
    }
    state_ = state;
    return true;
}

bool SaveModemAudio::fail(std::string message) {
    cancel();
    state_ = State::Failed;
    message_ = std::move(message);
    return false;
}

bool SaveModemAudio::send(const SaveTransferManager::Payload& payload) {
    if (!open(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, State::Sending)) {
        return false;
    }
    const auto pcm = modulate_save_transfer(payload);
    if (!SDL_PutAudioStreamData(stream_.get(), pcm.data(), static_cast<int>(
            pcm.size() * sizeof(float))) ||
        !SDL_FlushAudioStream(stream_.get()) || !SDL_ResumeAudioStreamDevice(stream_.get())) {
        return fail("Could not play the Memory Card signal.");
    }
    deadline_ = SDL_GetTicks() + pcm.size() * 1000 / kSaveModemSampleRate + 350;
    message_ = "Sending Memory Card...";
    return true;
}

bool SaveModemAudio::listen() {
    if (!open(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, State::Listening)) {
        return false;
    }
    if (!SDL_ResumeAudioStreamDevice(stream_.get())) {
        return fail("Could not start the microphone.");
    }
    receiver_.emplace();
    deadline_ = SDL_GetTicks() + 24000;
    message_ = "Listening. Choose Send on the other device.";
    return true;
}

void SaveModemAudio::cancel() {
    stream_.reset();
    receiver_.reset();
    received_.reset();
    state_ = State::Idle;
    message_.clear();
}

void SaveModemAudio::update() {
    if (state_ == State::Sending && SDL_GetTicks() >= deadline_) {
        if (SDL_GetAudioStreamQueued(stream_.get()) > 0) {
            (void)fail("Audio output stalled. Check the playback device and try again.");
            return;
        }
        stream_.reset();
        state_ = State::Sent;
        message_ = "Signal played. Check the receiving device.";
        return;
    }
    if (state_ != State::Listening) {
        return;
    }
    std::array<float, 2048> buffer{};
    for (unsigned chunk = 0; chunk < 16; ++chunk) {
        const int bytes = SDL_GetAudioStreamData(stream_.get(), buffer.data(), sizeof(buffer));
        if (bytes < 0) {
            (void)fail("Microphone disconnected. Try again.");
            return;
        }
        if (bytes == 0) {
            break;
        }
        auto payload = receiver_->consume(std::span{buffer}.first(bytes / sizeof(float)));
        if (payload && SaveTransferManager::parse(*payload)) {
            stream_.reset();
            receiver_.reset();
            received_ = *payload;
            state_ = State::Received;
            message_ = "Memory Card received.";
            return;
        }
    }
    if (SDL_GetTicks() >= deadline_) {
        (void)fail("No valid signal. Check microphone access and volume, then retry.");
    }
}

}  // namespace smashset::platform
