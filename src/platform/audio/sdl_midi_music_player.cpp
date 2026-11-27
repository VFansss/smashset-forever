#include "platform/audio/music_player.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/binary_io.hpp"
#include "core/midi_synth.hpp"

namespace smashset::platform {

namespace {

constexpr int kOutputChannels = 2;
constexpr std::size_t kRenderChunkFrames = 512U;
constexpr std::size_t kPrimeFrames = 2048U;
constexpr int kTargetQueuedBytes =
    static_cast<int>(kPrimeFrames) * kOutputChannels * static_cast<int>(sizeof(float));

class SdlMidiMusicPlayer final : public IMusicPlayer {
public:
    SdlMidiMusicPlayer() {
        device_ = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
        if (device_ == 0) {
            return;
        }
        const SDL_AudioSpec synth_spec{
            SDL_AUDIO_F32,
            kOutputChannels,
            static_cast<int>(smashset::MidiSynthesizer::kDefaultSampleRate),
        };
        stream_ = SDL_CreateAudioStream(&synth_spec, nullptr);
        if (stream_ == nullptr || !SDL_BindAudioStream(device_, stream_)) {
            if (stream_ != nullptr) {
                SDL_DestroyAudioStream(stream_);
                stream_ = nullptr;
            }
            SDL_CloseAudioDevice(device_);
            device_ = 0;
        }
    }

    ~SdlMidiMusicPlayer() override {
        if (stream_ != nullptr) {
            SDL_DestroyAudioStream(stream_);
            stream_ = nullptr;
        }
        if (device_ != 0) {
            SDL_CloseAudioDevice(device_);
            device_ = 0;
        }
    }

    bool load_soundfont_from_memory(std::span<const std::uint8_t> sf2_bytes) override {
        if (!synth_.load_soundfont_from_memory(sf2_bytes)) {
            return false;
        }
        if (stream_ != nullptr && synth_.is_playing() && !paused_) {
            SDL_ClearAudioStream(stream_);
            pump_frames(kPrimeFrames);
        }
        return true;
    }

    bool play_from_memory(std::span<const std::uint8_t> midi_bytes, bool loop) override {
        if (stream_ == nullptr || device_ == 0) {
            return false;
        }
        SDL_ClearAudioStream(stream_);
        if (!synth_.load_from_memory(midi_bytes, loop)) {
            paused_ = false;
            return false;
        }
        paused_ = false;
        SDL_ResumeAudioDevice(device_);
        pump_frames(kPrimeFrames);
        return true;
    }

    bool play(const std::filesystem::path& path, bool loop) override {
        auto bytes = smashset::detail::read_binary_file(path, "midi");
        if (!bytes.ok()) {
            return false;
        }
        return play_from_memory(bytes.value(), loop);
    }

    void stop() override {
        synth_.stop();
        paused_ = false;
        if (stream_ != nullptr) {
            SDL_ClearAudioStream(stream_);
        }
    }

    void pause() override {
        if (synth_.is_playing() && !paused_) {
            paused_ = true;
            if (stream_ != nullptr) {
                SDL_ClearAudioStream(stream_);
            }
        }
    }

    void resume() override {
        if (synth_.is_playing() && paused_) {
            paused_ = false;
            pump_frames(kPrimeFrames);
        }
    }

    void update() override {
        if (stream_ == nullptr || !synth_.is_playing() || paused_) {
            return;
        }
        while (SDL_GetAudioStreamQueued(stream_) < kTargetQueuedBytes) {
            if (!pump_frames(kRenderChunkFrames)) {
                break;
            }
        }
    }

    [[nodiscard]] bool has_soundfont() const noexcept override { return synth_.has_soundfont(); }
    [[nodiscard]] bool is_playing() const noexcept override { return synth_.is_playing(); }
    [[nodiscard]] std::string_view name() const noexcept override { return "SdlMidiMusicPlayer"; }

private:
    bool pump_frames(std::size_t total_frames) {
        if (stream_ == nullptr || !synth_.is_playing()) {
            return false;
        }
        std::array<float, kRenderChunkFrames * kOutputChannels> chunk{};
        std::size_t remaining = total_frames;
        while (remaining > 0U && synth_.is_playing()) {
            const std::size_t n = std::min(remaining, kRenderChunkFrames);
            const std::size_t rendered = synth_.render_frames(chunk.data(), n);
            if (rendered == 0U) {
                break;
            }
            if (!SDL_PutAudioStreamData(
                    stream_,
                    chunk.data(),
                    static_cast<int>(rendered * kOutputChannels * sizeof(float)))) {
                return false;
            }
            remaining -= rendered;
        }
        return synth_.is_playing();
    }

    SDL_AudioDeviceID device_ = 0;
    SDL_AudioStream* stream_ = nullptr;
    smashset::MidiSynthesizer synth_;
    bool paused_ = false;
};

}  // namespace

std::unique_ptr<IMusicPlayer> create_sdl_midi_music_player() {
    auto player = std::make_unique<SdlMidiMusicPlayer>();
    if (!player) {
        return create_null_music_player();
    }
    return player;
}

}  // namespace smashset::platform
