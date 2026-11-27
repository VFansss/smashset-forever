#include "core/soundfont_backend.hpp"

#include <algorithm>
#include <limits>
#include <utility>

#define TSF_NO_STDIO
#define TSF_IMPLEMENTATION

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wdouble-promotion"
#pragma GCC diagnostic ignored "-Wconversion"
#endif

#include <tsf.h>

#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace smashset {

namespace {

constexpr std::uint8_t kDefaultReverbSend = 40U;
constexpr std::uint8_t kPercussionChannel = 9U;
constexpr int kPercussionBank = 128;

}  // namespace

SoundFontBackend::~SoundFontBackend() noexcept {
    unload();
}

SoundFontBackend::SoundFontBackend(SoundFontBackend&& other) noexcept
    : tsf_(std::exchange(other.tsf_, nullptr)),
      gs_bank_msb_(other.gs_bank_msb_),
      gs_bank_lsb_(other.gs_bank_lsb_),
      reverb_send_(other.reverb_send_) {}

SoundFontBackend& SoundFontBackend::operator=(SoundFontBackend&& other) noexcept {
    if (this != &other) {
        unload();
        tsf_ = std::exchange(other.tsf_, nullptr);
        gs_bank_msb_ = other.gs_bank_msb_;
        gs_bank_lsb_ = other.gs_bank_lsb_;
        reverb_send_ = other.reverb_send_;
    }
    return *this;
}

bool SoundFontBackend::load_from_memory(std::span<const std::uint8_t> sf2_bytes,
                                        std::uint32_t sample_rate,
                                        int max_voices) {
    if (sf2_bytes.empty() ||
        sf2_bytes.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return false;
    }

    tsf* loaded = tsf_load_memory(sf2_bytes.data(), static_cast<int>(sf2_bytes.size()));
    if (loaded == nullptr) {
        return false;
    }
    if (tsf_get_presetcount(loaded) <= 0) {
        tsf_close(loaded);
        return false;
    }

    tsf_set_output(loaded, TSF_STEREO_INTERLEAVED, static_cast<int>(sample_rate), -4.0f);
    tsf_set_max_voices(loaded, std::max(1, max_voices));

    unload();
    tsf_ = loaded;
    reset_channels();
    return true;
}

void SoundFontBackend::unload() noexcept {
    if (tsf_ != nullptr) {
        tsf_close(tsf_);
        tsf_ = nullptr;
    }
    gs_bank_msb_.fill(0U);
    gs_bank_lsb_.fill(0U);
    reverb_send_.fill(kDefaultReverbSend);
}

void SoundFontBackend::reset_channels() noexcept {
    gs_bank_msb_.fill(0U);
    gs_bank_lsb_.fill(0U);
    reverb_send_.fill(kDefaultReverbSend);
    if (tsf_ == nullptr) {
        return;
    }

    tsf_reset(tsf_);
    const int fallback_melodic = std::max(0, tsf_get_presetindex(tsf_, 0, 0));
    for (int ch = 0; ch < 16; ++ch) {
        if (ch == kPercussionChannel) {
            tsf_channel_set_bank(tsf_, ch, kPercussionBank);
            if (!tsf_channel_set_presetnumber(tsf_, ch, 0, 1)) {
                tsf_channel_set_presetindex(tsf_, ch, fallback_melodic);
            }
        } else {
            tsf_channel_set_bank(tsf_, ch, 0);
            if (!tsf_channel_set_presetnumber(tsf_, ch, 0, 0)) {
                tsf_channel_set_presetindex(tsf_, ch, fallback_melodic);
            }
        }
        tsf_channel_midi_control(tsf_, ch, 7, 100);
        tsf_channel_midi_control(tsf_, ch, 11, 127);
        tsf_channel_midi_control(tsf_, ch, 10, 64);
        tsf_channel_set_pitchrange(tsf_, ch, 2.0f);
        tsf_channel_set_pitchwheel(tsf_, ch, 8192);
    }
}

void SoundFontBackend::note_on(std::uint8_t ch,
                               std::uint8_t note,
                               std::uint8_t velocity) noexcept {
    if (tsf_ == nullptr || ch >= 16U) {
        return;
    }
    if (velocity == 0U) {
        note_off(ch, note);
        return;
    }
    const float vel_norm = std::clamp(static_cast<float>(velocity) / 127.0f, 0.0f, 1.0f);
    (void)tsf_channel_note_on(tsf_, ch, note & 0x7FU, vel_norm);
}

void SoundFontBackend::note_off(std::uint8_t ch, std::uint8_t note) noexcept {
    if (tsf_ == nullptr || ch >= 16U) {
        return;
    }
    tsf_channel_note_off(tsf_, ch, note & 0x7FU);
}

void SoundFontBackend::program_change(std::uint8_t ch, std::uint8_t program) noexcept {
    if (tsf_ == nullptr || ch >= 16U) {
        return;
    }
    const int prog = static_cast<int>(program & 0x7FU);
    if (ch == kPercussionChannel) {
        tsf_channel_set_bank(tsf_, ch, kPercussionBank);
        if (!tsf_channel_set_presetnumber(tsf_, ch, prog, 1)) {
            tsf_channel_set_presetindex(tsf_, ch, 0);
        }
        return;
    }

    // Resolve Roland GS bank MSB variation explicitly without merging CC 32 into bank 128.
    int preset_idx = tsf_get_presetindex(tsf_, static_cast<int>(gs_bank_msb_[ch]), prog);
    if (preset_idx < 0) {
        preset_idx = tsf_get_presetindex(tsf_, 0, prog);
    }
    if (preset_idx < 0) {
        preset_idx = tsf_get_presetindex(tsf_, 0, 0);
    }
    if (preset_idx < 0) {
        preset_idx = 0;
    }
    tsf_channel_set_presetindex(tsf_, ch, preset_idx);
}

void SoundFontBackend::control_change(std::uint8_t ch,
                                      std::uint8_t cc,
                                      std::uint8_t value) noexcept {
    if (ch >= 16U) {
        return;
    }
    const std::uint8_t masked_cc = cc & 0x7FU;
    const std::uint8_t masked_val = value & 0x7FU;

    // Intercept Bank Select MSB/LSB instead of forwarding to tsf_channel_midi_control,
    // which bitwise-combines MSB<<7 | LSB (turning GS Bank 1 + LSB 0 into percussion bank 128).
    if (masked_cc == 0U) {
        gs_bank_msb_[ch] = masked_val;
        return;
    }
    if (masked_cc == 32U) {
        gs_bank_lsb_[ch] = masked_val;
        return;
    }
    if (masked_cc == 91U) {
        reverb_send_[ch] = masked_val;
        return;
    }

    if (tsf_ == nullptr) {
        return;
    }

    if (masked_cc == 121U) {
        gs_bank_msb_[ch] = 0U;
        gs_bank_lsb_[ch] = 0U;
        reverb_send_[ch] = kDefaultReverbSend;
        tsf_channel_midi_control(tsf_, ch, 121, 0);
        if (ch == kPercussionChannel) {
            tsf_channel_set_bank(tsf_, ch, kPercussionBank);
        }
        return;
    }

    tsf_channel_midi_control(tsf_, ch, masked_cc, masked_val);
}

void SoundFontBackend::pitch_bend(std::uint8_t ch, int raw14) noexcept {
    if (tsf_ == nullptr || ch >= 16U) {
        return;
    }
    tsf_channel_set_pitchwheel(tsf_, ch, std::clamp(raw14, 0, 16383));
}

void SoundFontBackend::render_float(float* interleaved_out, std::size_t frame_count) noexcept {
    if (tsf_ == nullptr || interleaved_out == nullptr || frame_count == 0U) {
        return;
    }
    tsf_render_float(tsf_, interleaved_out, static_cast<int>(frame_count), 0);
}

int SoundFontBackend::active_voice_count() const noexcept {
    return (tsf_ != nullptr) ? tsf_active_voice_count(tsf_) : 0;
}

int SoundFontBackend::preset_count() const noexcept {
    return (tsf_ != nullptr) ? tsf_get_presetcount(tsf_) : 0;
}

float SoundFontBackend::reverb_wet_level() const noexcept {
    std::uint32_t sum = 0U;
    for (const std::uint8_t send : reverb_send_) {
        sum += send;
    }
    return static_cast<float>(sum) / (16.0f * 127.0f);
}

}  // namespace smashset
