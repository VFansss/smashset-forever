#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace smashset {

/// Portable in-memory General MIDI (SMF Format 0 & 1) polyphonic synthesizer.
class MidiSynthesizer {
public:
    static constexpr std::uint32_t kDefaultSampleRate = 44100U;
    static constexpr std::size_t kChannelCount = 16U;
    static constexpr std::size_t kMaxVoices = 48U;

    struct Event {
        std::uint64_t sample_offset = 0;
        std::uint8_t status = 0;
        std::uint8_t data1 = 0;
        std::uint8_t data2 = 0;
    };

    struct ChannelState {
        std::uint8_t program = 0;
        std::uint8_t volume = 100;
        std::uint8_t expression = 127;
        std::uint8_t pan = 64;
        bool sustain = false;
        std::int16_t pitch_bend = 0;  // [-8192, +8191]
        float pitch_semitones = 0.0f;
    };

    struct Voice {
        bool active = false;
        bool sustained = false;
        bool is_drum = false;
        std::uint8_t channel = 0;
        std::uint8_t note = 0;
        std::uint8_t program = 0;
        std::uint8_t velocity = 100;
        std::uint8_t env_stage = 0;  // 0=idle, 1=attack, 2=decay, 3=sustain, 4=release
        float env = 0.0f;
        float mod_env = 1.0f;
        float carrier_phase = 0.0f;
        float mod_phase = 0.0f;
        float sub_phase = 0.0f;
        float lfo_phase = 0.0f;
        float base_freq = 440.0f;
        float noise_lp = 0.0f;
        std::uint32_t age = 0;
        std::uint32_t rng_state = 0x12345678U;
    };

    MidiSynthesizer() = default;

    bool load_from_memory(std::span<const std::uint8_t> smf_bytes, bool loop = true);
    void stop() noexcept;
    void reset() noexcept;

    /// Renders stereo interleaved float32 PCM (`2 * frame_count` floats) at 44.1 kHz.
    std::size_t render_frames(float* interleaved_out, std::size_t frame_count) noexcept;

    [[nodiscard]] bool is_loaded() const noexcept { return !events_.empty(); }
    [[nodiscard]] bool is_playing() const noexcept { return playing_; }
    [[nodiscard]] bool loop_enabled() const noexcept { return loop_; }
    [[nodiscard]] std::uint32_t sample_rate() const noexcept { return kDefaultSampleRate; }
    [[nodiscard]] std::size_t event_count() const noexcept { return events_.size(); }
    [[nodiscard]] std::uint64_t total_samples() const noexcept { return total_samples_; }
    [[nodiscard]] std::uint64_t position_samples() const noexcept { return current_sample_; }

private:
    void reset_channels_and_voices() noexcept;
    void handle_midi_event(const Event& ev) noexcept;
    void trigger_note_on(std::uint8_t ch, std::uint8_t note, std::uint8_t vel) noexcept;
    void trigger_note_off(std::uint8_t ch, std::uint8_t note) noexcept;
    void release_sustained_on_channel(std::uint8_t ch) noexcept;
    void all_notes_off_on_channel(std::uint8_t ch, bool immediate) noexcept;
    void update_channel_pitch(std::uint8_t ch) noexcept;

    std::vector<Event> events_;
    std::size_t next_event_index_ = 0;
    std::uint64_t current_sample_ = 0;
    std::uint64_t total_samples_ = 0;
    bool playing_ = false;
    bool loop_ = true;
    std::uint32_t voice_age_counter_ = 0;

    ChannelState channels_[kChannelCount]{};
    Voice voices_[kMaxVoices]{};
};

}  // namespace smashset
