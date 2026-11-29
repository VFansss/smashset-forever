#include "platform/audio/save_modem_audio.hpp"

#include <algorithm>
#include <array>
#include <cmath>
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

bool SaveModemAudio::send(const SaveTransferManager::Payload& payload, SaveAudioBand band) {
    if (!open(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, State::Sending)) {
        return false;
    }
    outgoing_ = modulate_save_transfer(payload, band);
    if (!SDL_PutAudioStreamData(stream_.get(), outgoing_.data(), static_cast<int>(
            outgoing_.size() * sizeof(float))) || !SDL_ResumeAudioStreamDevice(stream_.get())) {
        return fail("Could not play the Memory Card signal.");
    }
    deadline_ = SDL_GetTicks() + outgoing_.size() * 1000 / kSaveModemSampleRate + 3000;
    message_ = "Repeating Memory Card signal.";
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
    deadline_ = SDL_GetTicks() + 45000;
    message_ = "Listening. Choose Send on the other device.";
    return true;
}

void SaveModemAudio::cancel() {
    stream_.reset();
    receiver_.reset();
    received_.reset();
    outgoing_.clear();
    microphone_db_.reset();
    heard_input_ = false;
    state_ = State::Idle;
    message_.clear();
}

void SaveModemAudio::update() {
    if (state_ == State::Sending) {
        const int queued = SDL_GetAudioStreamQueued(stream_.get());
        constexpr int refill_threshold = kSaveModemSampleRate / 10 * sizeof(float);
        if (queued >= 0 && queued <= refill_threshold &&
            SDL_PutAudioStreamData(stream_.get(), outgoing_.data(),
                                   static_cast<int>(outgoing_.size() * sizeof(float)))) {
            deadline_ = SDL_GetTicks() + outgoing_.size() * 1000 / kSaveModemSampleRate + 3000;
        } else if (queued < 0 || SDL_GetTicks() >= deadline_) {
            (void)fail("Audio output stalled. Check the playback device.");
        }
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
        const auto pcm = std::span{buffer}.first(bytes / sizeof(float));
        double energy = 0.0;
        for (float sample : pcm) {
            energy += static_cast<double>(sample) * sample;
        }
        microphone_db_ = static_cast<int>(10 * std::log10(
            std::clamp(energy / pcm.size(), 1e-6, 1.0)));
        heard_input_ = heard_input_ || *microphone_db_ > -60;
        auto payload = receiver_->consume(pcm);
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
        if (!microphone_db_) {
            (void)fail("No microphone samples. Check input and permissions.");
        } else if (!heard_input_) {
            (void)fail("Microphone is silent. Check mute and input device.");
        } else {
            (void)fail("Sound detected, but no valid Memory Card signal.");
        }
    }
}

}  // namespace smashset::platform
