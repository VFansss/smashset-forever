#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "core/soundfont_backend.hpp"

namespace smashset {

/// Lightweight stereo Schroeder reverb tail processor (no per-frame heap allocations).
class StereoMidiReverb {
public:
    void clear() noexcept;
    void process(float* interleaved_out, std::size_t frame_count, float wet_level) noexcept;

private:
    void ensure_initialized();

    static constexpr std::size_t kCombCount = 4U;
    static constexpr std::size_t kAllpassCount = 2U;

    std::vector<float> storage_;
    std::array<std::size_t, kCombCount * 2U> comb_pos_{};
    std::array<float, kCombCount * 2U> comb_lp_{};
    std::array<std::size_t, kAllpassCount * 2U> ap_pos_{};
};

/// Portable in-memory General MIDI / Roland GS synthesizer with optional SoundFont backend.
class MidiSynthesizer {
public:
    static constexpr std::uint32_t kDefaultSampleRate = 44100U;
    static constexpr std::size_t kChannelCount = 16U;
    static constexpr std::size_t kMaxVoices = 64U;

    struct Event {
        std::uint64_t sample_offset = 0;
        std::uint8_t status = 0;
        std::uint8_t data1 = 0;
        std::uint8_t data2 = 0;
    };

    struct ChannelState {
        std::uint8_t program = 0;
        std::uint8_t bank_msb = 0;
        std::uint8_t bank_lsb = 0;
        std::uint8_t volume = 100;
        std::uint8_t expression = 127;
        std::uint8_t pan = 64;
        std::uint8_t reverb_send = 40;
        std::uint8_t rpn_msb = 127;
        std::uint8_t rpn_lsb = 127;
        bool sustain = false;
        std::int16_t pitch_bend = 0;  // [-8192, +8191]
        float pitch_range_semitones = 2.0f;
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

    bool load_soundfont_from_memory(std::span<const std::uint8_t> sf2_bytes);
    void unload_soundfont() noexcept;

    bool load_from_memory(std::span<const std::uint8_t> smf_bytes, bool loop = true);
    void stop() noexcept;
    void reset() noexcept;

    /// Renders stereo interleaved float32 PCM (`2 * frame_count` floats) at 44.1 kHz.
    std::size_t render_frames(float* interleaved_out, std::size_t frame_count) noexcept;

    [[nodiscard]] bool has_soundfont() const noexcept { return soundfont_.is_loaded(); }
    [[nodiscard]] int soundfont_preset_count() const noexcept { return soundfont_.preset_count(); }
    [[nodiscard]] bool is_loaded() const noexcept { return !events_.empty(); }
    [[nodiscard]] bool is_playing() const noexcept { return playing_; }
    [[nodiscard]] bool loop_enabled() const noexcept { return loop_; }
    [[nodiscard]] std::uint32_t sample_rate() const noexcept { return kDefaultSampleRate; }
    [[nodiscard]] std::size_t event_count() const noexcept { return events_.size(); }
    [[nodiscard]] std::uint64_t total_samples() const noexcept { return total_samples_; }
    [[nodiscard]] std::uint64_t position_samples() const noexcept { return current_sample_; }

private:
    void reset_channels_and_voices() noexcept;
    void clear_fallback_voices() noexcept;
    void replay_channel_state_to_soundfont() noexcept;
    void handle_midi_event(const Event& ev, bool forward_to_soundfont) noexcept;
    void trigger_note_on(std::uint8_t ch, std::uint8_t note, std::uint8_t vel) noexcept;
    void trigger_note_off(std::uint8_t ch, std::uint8_t note) noexcept;
    void release_sustained_on_channel(std::uint8_t ch) noexcept;
    void all_notes_off_on_channel(std::uint8_t ch, bool immediate) noexcept;
    void update_channel_pitch(std::uint8_t ch) noexcept;
    [[nodiscard]] float current_reverb_wet_level() const noexcept;
    [[nodiscard]] std::size_t render_soundfont_frames(float* interleaved_out,
                                                      std::size_t frame_count) noexcept;
    [[nodiscard]] std::size_t render_fallback_frames(float* interleaved_out,
                                                     std::size_t frame_count) noexcept;

    std::vector<Event> events_;
    std::size_t next_event_index_ = 0;
    std::uint64_t current_sample_ = 0;
    std::uint64_t total_samples_ = 0;
    bool playing_ = false;
    bool loop_ = true;
    std::uint32_t voice_age_counter_ = 0;

    SoundFontBackend soundfont_;
    StereoMidiReverb reverb_;
    ChannelState channels_[kChannelCount]{};
    Voice voices_[kMaxVoices]{};
};

}  // namespace smashset
