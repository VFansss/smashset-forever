#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

struct tsf;

namespace smashset {

/// RAII wrapper around TinySoundFont with Roland GS bank & percussion routing.
class SoundFontBackend {
public:
    SoundFontBackend() = default;
    ~SoundFontBackend() noexcept;

    SoundFontBackend(const SoundFontBackend&) = delete;
    SoundFontBackend& operator=(const SoundFontBackend&) = delete;
    SoundFontBackend(SoundFontBackend&& other) noexcept;
    SoundFontBackend& operator=(SoundFontBackend&& other) noexcept;

    bool load_from_memory(std::span<const std::uint8_t> sf2_bytes,
                          std::uint32_t sample_rate = 44100U,
                          int max_voices = 64);
    void unload() noexcept;
    void reset_channels() noexcept;

    void note_on(std::uint8_t ch, std::uint8_t note, std::uint8_t velocity) noexcept;
    void note_off(std::uint8_t ch, std::uint8_t note) noexcept;
    void program_change(std::uint8_t ch, std::uint8_t program) noexcept;
    void control_change(std::uint8_t ch, std::uint8_t cc, std::uint8_t value) noexcept;
    void pitch_bend(std::uint8_t ch, int raw14) noexcept;

    void render_float(float* interleaved_out, std::size_t frame_count) noexcept;

    [[nodiscard]] bool is_loaded() const noexcept { return tsf_ != nullptr; }
    [[nodiscard]] int active_voice_count() const noexcept;
    [[nodiscard]] int preset_count() const noexcept;
    [[nodiscard]] float reverb_wet_level() const noexcept;

private:
    tsf* tsf_ = nullptr;
    std::array<std::uint8_t, 16> gs_bank_msb_{};
    std::array<std::uint8_t, 16> gs_bank_lsb_{};
    std::array<std::uint8_t, 16> reverb_send_{
        40U, 40U, 40U, 40U, 40U, 40U, 40U, 40U,
        40U, 40U, 40U, 40U, 40U, 40U, 40U, 40U,
    };
};

}  // namespace smashset
