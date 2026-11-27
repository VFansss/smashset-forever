#include "core/midi_synth.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "core/binary_io.hpp"

namespace smashset {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;
constexpr std::size_t kSineLutSize = 1024U;
constexpr float kSampleRateF = static_cast<float>(MidiSynthesizer::kDefaultSampleRate);

struct RawTickEvent {
    std::uint64_t tick = 0;
    std::size_t order = 0;
    bool is_tempo = false;
    std::uint32_t tempo_us = 500000U;
    std::uint8_t status = 0;
    std::uint8_t data1 = 0;
    std::uint8_t data2 = 0;
};

struct PatchSpec {
    float mod_ratio = 1.0f;
    float mod_depth = 1.5f;
    float mod_decay = 6.0f;
    std::uint8_t wave_mode = 0;  // 0=FM sine, 1=bright/saw, 2=square, 3=fifth, 4=overdrive, 5=noise
    float attack_sec = 0.008f;
    float decay_sec = 0.35f;
    float sustain_level = 0.45f;
    float release_sec = 0.18f;
    float detune_cents = 0.0f;
    float gain = 1.0f;
};

[[nodiscard]] const std::array<float, kSineLutSize + 1U>& sine_lut() noexcept {
    static const auto lut = []() {
        std::array<float, kSineLutSize + 1U> tbl{};
        for (std::size_t i = 0; i <= kSineLutSize; ++i) {
            tbl[i] = std::sin(kTwoPi * static_cast<float>(i) / static_cast<float>(kSineLutSize));
        }
        return tbl;
    }();
    return lut;
}

[[nodiscard]] float fast_sin(float phase_norm) noexcept {
    float wrapped = phase_norm - std::floor(phase_norm);
    const float idx_f = wrapped * static_cast<float>(kSineLutSize);
    const auto idx0 = static_cast<std::size_t>(idx_f) % kSineLutSize;
    const float frac = idx_f - std::floor(idx_f);
    const auto& tbl = sine_lut();
    return tbl[idx0] + (tbl[idx0 + 1U] - tbl[idx0]) * frac;
}

[[nodiscard]] std::uint32_t read_be_u16(std::span<const std::uint8_t> b, std::size_t off) noexcept {
    return (static_cast<std::uint32_t>(b[off]) << 8U) | b[off + 1U];
}

[[nodiscard]] std::uint32_t read_be_u32(std::span<const std::uint8_t> b, std::size_t off) noexcept {
    return (static_cast<std::uint32_t>(b[off]) << 24U) |
           (static_cast<std::uint32_t>(b[off + 1U]) << 16U) |
           (static_cast<std::uint32_t>(b[off + 2U]) << 8U) | b[off + 3U];
}

[[nodiscard]] bool read_vlq(std::span<const std::uint8_t> trk,
                            std::size_t& pos,
                            std::uint32_t& out) noexcept {
    out = 0U;
    for (int i = 0; i < 4; ++i) {
        if (pos >= trk.size()) {
            return false;
        }
        const std::uint8_t c = trk[pos++];
        out = (out << 7U) | static_cast<std::uint32_t>(c & 0x7FU);
        if ((c & 0x80U) == 0U) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] float note_freq_hz(std::uint8_t note, float bend_semitones) noexcept {
    return 440.0f * std::pow(2.0f, (static_cast<float>(note) - 69.0f + bend_semitones) / 12.0f);
}

[[nodiscard]] PatchSpec patch_for_program(std::uint8_t prog) noexcept {
    if (prog <= 3U) {  // Piano / Electric Grand
        return PatchSpec{1.0f, 1.8f, 5.5f, 0U, 0.004f, 0.45f, 0.12f, 0.16f, (prog == 2U ? 7.0f : 0.0f), 1.05f};
    }
    if (prog <= 7U) {  // Electric Piano / Harpsichord
        return PatchSpec{14.0f, 1.2f, 8.0f, 0U, 0.004f, 0.55f, 0.25f, 0.20f, 5.0f, 0.95f};
    }
    if (prog <= 15U) {  // Chromatic Percussion (Vibraphone, Marimba, Glockenspiel)
        const bool sustain_mallet = (prog == 11U);
        return PatchSpec{4.0f, 1.4f, 11.0f, 0U, 0.003f, 0.35f, sustain_mallet ? 0.2f : 0.0f, 0.18f, 0.0f, 1.0f};
    }
    if (prog <= 23U) {  // Organ / Rock Organ
        return PatchSpec{2.0f, 1.6f, 0.6f, 2U, 0.008f, 0.12f, 0.85f, 0.08f, 4.0f, 0.85f};
    }
    if (prog == 28U) {  // Muted Guitar
        return PatchSpec{2.0f, 2.2f, 18.0f, 0U, 0.003f, 0.11f, 0.0f, 0.06f, 0.0f, 1.0f};
    }
    if (prog == 29U || prog == 30U) {  // Overdriven / Distortion Guitar
        return PatchSpec{1.0f, 2.8f, 2.5f, 4U, 0.006f, 0.25f, 0.72f, 0.12f, 6.0f, 0.88f};
    }
    if (prog == 31U) {  // Guitar Harmonics
        return PatchSpec{3.0f, 1.2f, 5.0f, 0U, 0.005f, 0.45f, 0.18f, 0.22f, 0.0f, 0.9f};
    }
    if (prog <= 27U) {  // Acoustic / Clean Guitar
        return PatchSpec{2.0f, 1.7f, 6.5f, 1U, 0.004f, 0.42f, 0.10f, 0.14f, 0.0f, 0.95f};
    }
    if (prog >= 32U && prog <= 39U) {  // Bass (Acoustic, Fretless, Slap, Synth Bass)
        const bool synth_bass = (prog >= 36U);
        return PatchSpec{synth_bass ? 1.0f : 2.0f,
                         synth_bass ? 3.0f : 1.5f,
                         synth_bass ? 9.0f : 6.0f,
                         static_cast<std::uint8_t>(synth_bass ? 1U : 0U),
                         0.003f,
                         0.28f,
                         0.45f,
                         0.10f,
                         0.0f,
                         1.15f};
    }
    if (prog == 45U) {  // Pizzicato Strings
        return PatchSpec{2.0f, 1.2f, 14.0f, 0U, 0.002f, 0.14f, 0.0f, 0.07f, 0.0f, 1.05f};
    }
    if (prog >= 40U && prog <= 55U) {  // Violin / Strings / Choir / Orchestra Hit
        if (prog == 55U) {
            return PatchSpec{1.5f, 2.6f, 8.0f, 4U, 0.003f, 0.35f, 0.05f, 0.15f, 12.0f, 0.9f};
        }
        return PatchSpec{1.0f, 1.1f, 0.5f, 1U, 0.045f, 0.20f, 0.78f, 0.24f, 9.0f, 0.78f};
    }
    if (prog >= 56U && prog <= 63U) {  // Brass / Synth Brass
        return PatchSpec{1.0f, 2.2f, 3.5f, 1U, 0.018f, 0.22f, 0.70f, 0.14f, 7.0f, 0.85f};
    }
    if (prog >= 64U && prog <= 79U) {  // Reed / Pipe
        return PatchSpec{3.0f, 1.4f, 1.2f, 2U, 0.015f, 0.18f, 0.75f, 0.14f, 0.0f, 0.85f};
    }
    if (prog == 80U) {  // Lead 1 (Square)
        return PatchSpec{2.0f, 0.6f, 0.5f, 2U, 0.006f, 0.15f, 0.80f, 0.10f, 4.0f, 0.78f};
    }
    if (prog == 86U) {  // Lead 7 (Fifths)
        return PatchSpec{1.5f, 1.0f, 1.0f, 3U, 0.006f, 0.18f, 0.78f, 0.12f, 6.0f, 0.78f};
    }
    if (prog >= 81U && prog <= 87U) {  // Saw & Synth Leads
        return PatchSpec{1.0f, 1.3f, 1.2f, 1U, 0.006f, 0.18f, 0.76f, 0.12f, 8.0f, 0.80f};
    }
    if (prog >= 88U && prog <= 103U) {  // Pads (Crystal 98, Atmosphere 99)
        const bool crystal = (prog == 98U);
        return PatchSpec{crystal ? 5.0f : 2.0f,
                         crystal ? 2.1f : 1.0f,
                         crystal ? 5.0f : 0.4f,
                         0U,
                         crystal ? 0.008f : 0.070f,
                         0.45f,
                         0.65f,
                         0.32f,
                         8.0f,
                         0.78f};
    }
    if (prog == 118U) {  // Synth Drum
        return PatchSpec{1.0f, 1.8f, 15.0f, 0U, 0.002f, 0.18f, 0.0f, 0.08f, 0.0f, 1.1f};
    }
    if (prog >= 120U) {  // SFX / Applause
        return PatchSpec{1.0f, 1.0f, 2.0f, 5U, 0.04f, 0.5f, 0.4f, 0.3f, 0.0f, 0.75f};
    }
    return PatchSpec{1.0f, 1.5f, 4.0f, 1U, 0.008f, 0.30f, 0.60f, 0.14f, 0.0f, 0.85f};
}

[[nodiscard]] float next_noise(std::uint32_t& state) noexcept {
    state = state * 1664525U + 1013904223U;
    return static_cast<float>(static_cast<std::int32_t>(state >> 1U) - 0x3FFFFFFF) /
           static_cast<float>(0x40000000);
}

[[nodiscard]] float synthesize_drum_sample(MidiSynthesizer::Voice& v, float dt) noexcept {
    const float t = v.mod_phase;
    v.mod_phase += dt;
    const float noise = next_noise(v.rng_state);
    const std::uint8_t n = v.note;

    // Kick drum (35 Acoustic Bass Drum, 36 Bass Drum 1)
    if (n == 35U || n == 36U) {
        const float freq = 44.0f + 120.0f * std::exp(-t * 48.0f);
        v.carrier_phase += freq * dt;
        const float env = std::exp(-t * 14.0f);
        if (t > 0.35f) {
            v.active = false;
        }
        return fast_sin(v.carrier_phase) * env * 1.45f;
    }

    // Snare (38 Acoustic Snare, 40 Electric Snare)
    if (n == 38U || n == 40U) {
        const float freq = (n == 40U ? 210.0f : 185.0f) * (0.7f + 0.3f * std::exp(-t * 30.0f));
        v.carrier_phase += freq * dt;
        const float body = fast_sin(v.carrier_phase) * std::exp(-t * 22.0f) * 0.55f;
        const float snap = noise * std::exp(-t * 20.0f) * 0.75f;
        if (t > 0.30f) {
            v.active = false;
        }
        return (body + snap) * 1.15f;
    }

    // Rimshot / Side Stick (37) / Claves (75)
    if (n == 37U || n == 75U) {
        v.carrier_phase += (n == 75U ? 1400.0f : 720.0f) * dt;
        const float env = std::exp(-t * 60.0f);
        if (t > 0.12f) {
            v.active = false;
        }
        return (fast_sin(v.carrier_phase) * 0.75f + noise * 0.25f) * env;
    }

    // Hand Clap (39)
    if (n == 39U) {
        const float burst =
            (t < 0.032f && (static_cast<int>(t * 140.0f) % 2 == 0)) ? 1.0f : 0.45f;
        const float env = burst * std::exp(-t * 22.0f);
        if (t > 0.26f) {
            v.active = false;
        }
        return noise * env * 0.95f;
    }

    // Hi-Hats: 42 Closed, 44 Pedal, 46 Open
    if (n == 42U || n == 44U || n == 46U) {
        const bool is_open = (n == 46U);
        const float decay = is_open ? 9.5f : 56.0f;
        const float max_dur = is_open ? 0.55f : 0.12f;
        v.carrier_phase += 340.0f * dt;
        v.sub_phase += 810.0f * dt;
        const float hp = noise - v.noise_lp;
        v.noise_lp += 0.65f * hp;
        const float metallic =
            (fast_sin(v.carrier_phase) * fast_sin(v.sub_phase)) * 0.35f + hp * 0.65f;
        const float env = std::exp(-t * decay);
        if (t > max_dur) {
            v.active = false;
        }
        return metallic * env * (is_open ? 0.72f : 0.65f);
    }

    // Cymbals: Crash (49, 55, 57) & Ride (51, 52, 53, 59)
    if (n == 49U || n == 51U || n == 52U || n == 53U || n == 55U || n == 57U || n == 59U) {
        const bool is_ride = (n == 51U || n == 53U || n == 59U);
        const float decay = is_ride ? 5.0f : 2.6f;
        v.carrier_phase += (is_ride ? 920.0f : 610.0f) * dt;
        v.sub_phase += (is_ride ? 1480.0f : 1130.0f) * dt;
        const float hp = noise - v.noise_lp;
        v.noise_lp += 0.55f * hp;
        const float tone = fast_sin(v.carrier_phase) * fast_sin(v.sub_phase);
        const float env = std::exp(-t * decay);
        if (t > 1.4f) {
            v.active = false;
        }
        return (hp * 0.72f + tone * 0.28f) * env * 0.70f;
    }

    // Cowbell (56)
    if (n == 56U) {
        v.carrier_phase += 540.0f * dt;
        v.sub_phase += 800.0f * dt;
        const float sq1 = fast_sin(v.carrier_phase) >= 0.0f ? 0.5f : -0.5f;
        const float sq2 = fast_sin(v.sub_phase) >= 0.0f ? 0.5f : -0.5f;
        const float env = std::exp(-t * 18.0f);
        if (t > 0.28f) {
            v.active = false;
        }
        return (sq1 + sq2) * 0.55f * env;
    }

    // Shakers / Tambourine / Cabasa (54, 69, 70, 82)
    if (n == 54U || n == 69U || n == 70U || n == 82U) {
        const float hp = noise - v.noise_lp;
        v.noise_lp += 0.5f * hp;
        const float env = std::exp(-t * 36.0f);
        if (t > 0.15f) {
            v.active = false;
        }
        return hp * env * 0.65f;
    }

    // Toms, Congas, Bongos, Timbales (41,43,45,47,48,50,60..68)
    const float base = 70.0f + static_cast<float>(std::clamp<int>(n - 38, 0, 32)) * 6.5f;
    const float freq = base * (0.72f + 0.55f * std::exp(-t * 24.0f));
    v.carrier_phase += freq * dt;
    const float env = std::exp(-t * 11.5f);
    if (t > 0.42f) {
        v.active = false;
    }
    return fast_sin(v.carrier_phase) * env * 0.95f;
}

[[nodiscard]] float synthesize_melodic_sample(MidiSynthesizer::Voice& v,
                                              float pitch_semitones,
                                              float dt) noexcept {
    const PatchSpec patch = patch_for_program(v.program);

    // Update ADSR amplitude envelope.
    switch (v.env_stage) {
        case 1U:  // Attack
            v.env += dt / std::max(0.001f, patch.attack_sec);
            if (v.env >= 1.0f) {
                v.env = 1.0f;
                v.env_stage = 2U;
            }
            break;
        case 2U:  // Decay
            v.env -= (1.0f - patch.sustain_level) * (dt / std::max(0.01f, patch.decay_sec));
            if (v.env <= patch.sustain_level) {
                v.env = patch.sustain_level;
                v.env_stage = 3U;
                if (patch.sustain_level <= 0.001f) {
                    v.active = false;
                    return 0.0f;
                }
            }
            break;
        case 3U:  // Sustain
            v.env = patch.sustain_level;
            break;
        case 4U:  // Release
        default:
            v.env -= std::max(0.05f, v.env) * (dt / std::max(0.01f, patch.release_sec));
            if (v.env <= 0.0015f) {
                v.env = 0.0f;
                v.active = false;
                return 0.0f;
            }
            break;
    }

    v.mod_env *= std::exp(-patch.mod_decay * dt);
    const float bend_mul =
        (pitch_semitones == 0.0f) ? 1.0f : std::pow(2.0f, pitch_semitones / 12.0f);
    const float freq = v.base_freq * bend_mul;

    v.carrier_phase += freq * dt;
    v.carrier_phase -= std::floor(v.carrier_phase);
    v.mod_phase += freq * patch.mod_ratio * dt;
    v.mod_phase -= std::floor(v.mod_phase);

    if (patch.wave_mode == 5U) {
        return next_noise(v.rng_state) * v.env * patch.gain;
    }

    const float mod =
        fast_sin(v.mod_phase) * (patch.mod_depth * v.mod_env / kTwoPi);
    float sample = fast_sin(v.carrier_phase + mod);

    if (patch.wave_mode == 1U) {
        // Warm bandlimited saw-like blend (fundamental + 2nd + 3rd harmonic).
        const float h2 = 0.42f * fast_sin(v.carrier_phase * 2.0f);
        const float h3 = 0.20f * fast_sin(v.carrier_phase * 3.0f);
        sample = 0.65f * sample + h2 + h3;
    } else if (patch.wave_mode == 2U) {
        // Odd-harmonic square-ish / organ blend.
        const float h3 = 0.35f * fast_sin(v.carrier_phase * 3.0f);
        const float h5 = 0.18f * fast_sin(v.carrier_phase * 5.0f);
        sample = 0.68f * sample + h3 + h5;
    } else if (patch.wave_mode == 3U) {
        // Fifths lead: fundamental + perfect fifth (+7 semitones).
        const float fifth = fast_sin(v.carrier_phase * 1.4983f);
        sample = 0.62f * sample + 0.45f * fifth;
    } else if (patch.wave_mode == 4U) {
        // Overdriven guitar saturation + fifth harmonic.
        const float raw = sample * 2.4f + 0.35f * fast_sin(v.carrier_phase * 1.5f);
        sample = raw / (1.0f + std::abs(raw));
    }

    if (patch.detune_cents > 0.0f) {
        const float detune_mul = std::pow(2.0f, patch.detune_cents / 1200.0f);
        v.sub_phase += freq * detune_mul * dt;
        v.sub_phase -= std::floor(v.sub_phase);
        sample = 0.65f * sample + 0.40f * fast_sin(v.sub_phase);
    }

    return sample * v.env * patch.gain;
}

}  // namespace

void MidiSynthesizer::reset_channels_and_voices() noexcept {
    for (auto& ch : channels_) {
        ch = ChannelState{};
    }
    for (auto& v : voices_) {
        v = Voice{};
    }
}

void MidiSynthesizer::stop() noexcept {
    playing_ = false;
    next_event_index_ = 0;
    current_sample_ = 0;
    reset_channels_and_voices();
}

void MidiSynthesizer::reset() noexcept {
    events_.clear();
    total_samples_ = 0;
    loop_ = true;
    stop();
}

bool MidiSynthesizer::load_from_memory(std::span<const std::uint8_t> smf_bytes, bool loop) {
    reset();
    if (smf_bytes.size() < 14U || smf_bytes[0] != 'M' || smf_bytes[1] != 'T' ||
        smf_bytes[2] != 'h' || smf_bytes[3] != 'd') {
        return false;
    }
    const std::uint32_t hdr_len = read_be_u32(smf_bytes, 4U);
    if (hdr_len < 6U || 8U + hdr_len > smf_bytes.size()) {
        return false;
    }
    const std::uint32_t format = read_be_u16(smf_bytes, 8U);
    const std::uint32_t ntracks = read_be_u16(smf_bytes, 10U);
    const std::uint32_t division = read_be_u16(smf_bytes, 12U);
    if (format > 1U || ntracks == 0U || division == 0U || (division & 0x8000U) != 0U) {
        return false;
    }

    std::vector<RawTickEvent> raw_events;
    std::uint64_t max_eot_tick = 0U;
    std::size_t order_counter = 0U;
    std::size_t pos = 8U + hdr_len;

    for (std::uint32_t trk = 0; trk < ntracks; ++trk) {
        if (pos + 8U > smf_bytes.size() || smf_bytes[pos] != 'M' || smf_bytes[pos + 1U] != 'T' ||
            smf_bytes[pos + 2U] != 'r' || smf_bytes[pos + 3U] != 'k') {
            break;
        }
        const std::uint32_t trk_len = read_be_u32(smf_bytes, pos + 4U);
        pos += 8U;
        if (pos + trk_len > smf_bytes.size()) {
            break;
        }

        const std::span<const std::uint8_t> track = smf_bytes.subspan(pos, trk_len);
        pos += trk_len;

        std::size_t tpos = 0U;
        std::uint64_t abs_tick = 0U;
        std::uint8_t running_status = 0U;

        while (tpos < track.size()) {
            std::uint32_t delta = 0U;
            if (!read_vlq(track, tpos, delta) || tpos >= track.size()) {
                break;
            }
            abs_tick += delta;

            std::uint8_t status = track[tpos];
            if ((status & 0x80U) != 0U) {
                ++tpos;
                if (status < 0xF0U) {
                    running_status = status;
                } else {
                    running_status = 0U;
                }
            } else {
                if (running_status == 0U) {
                    break;
                }
                status = running_status;
            }

            if (status == 0xFFU) {
                if (tpos >= track.size()) {
                    break;
                }
                const std::uint8_t meta_type = track[tpos++];
                std::uint32_t meta_len = 0U;
                if (!read_vlq(track, tpos, meta_len) || tpos + meta_len > track.size()) {
                    break;
                }
                if (meta_type == 0x51U && meta_len == 3U) {
                    const std::uint32_t tempo_us =
                        (static_cast<std::uint32_t>(track[tpos]) << 16U) |
                        (static_cast<std::uint32_t>(track[tpos + 1U]) << 8U) | track[tpos + 2U];
                    if (tempo_us > 0U) {
                        RawTickEvent ev;
                        ev.tick = abs_tick;
                        ev.order = order_counter++;
                        ev.is_tempo = true;
                        ev.tempo_us = tempo_us;
                        raw_events.push_back(ev);
                    }
                } else if (meta_type == 0x2FU) {
                    max_eot_tick = std::max(max_eot_tick, abs_tick);
                    tpos += meta_len;
                    break;
                }
                tpos += meta_len;
                continue;
            }

            if (status == 0xF0U || status == 0xF7U) {
                std::uint32_t syx_len = 0U;
                if (!read_vlq(track, tpos, syx_len) || tpos + syx_len > track.size()) {
                    break;
                }
                tpos += syx_len;
                continue;
            }

            const std::uint8_t hi = status & 0xF0U;
            if (hi < 0x80U || hi >= 0xF0U) {
                break;
            }
            const bool one_data_byte = (hi == 0xC0U || hi == 0xD0U);
            const std::size_t need = one_data_byte ? 1U : 2U;
            if (tpos + need > track.size()) {
                break;
            }
            const std::uint8_t d1 = track[tpos++];
            const std::uint8_t d2 = one_data_byte ? 0U : track[tpos++];

            RawTickEvent ev;
            ev.tick = abs_tick;
            ev.order = order_counter++;
            ev.status = status;
            ev.data1 = d1;
            ev.data2 = d2;
            raw_events.push_back(ev);
        }
        max_eot_tick = std::max(max_eot_tick, abs_tick);
    }

    if (raw_events.empty()) {
        return false;
    }

    std::sort(raw_events.begin(), raw_events.end(), [](const RawTickEvent& a, const RawTickEvent& b) {
        if (a.tick != b.tick) {
            return a.tick < b.tick;
        }
        if (a.is_tempo != b.is_tempo) {
            return a.is_tempo && !b.is_tempo;
        }
        return a.order < b.order;
    });

    double current_tempo_us = 500000.0;  // 120 BPM default
    double elapsed_seconds = 0.0;
    std::uint64_t prev_tick = 0U;

    events_.reserve(raw_events.size());
    for (const auto& raw : raw_events) {
        const std::uint64_t dt_ticks = raw.tick - prev_tick;
        if (dt_ticks > 0U) {
            elapsed_seconds +=
                (static_cast<double>(dt_ticks) * current_tempo_us) /
                (static_cast<double>(division) * 1'000'000.0);
            prev_tick = raw.tick;
        }
        if (raw.is_tempo) {
            current_tempo_us = static_cast<double>(raw.tempo_us);
        } else {
            const auto sample_off = static_cast<std::uint64_t>(elapsed_seconds * kSampleRateF);
            events_.push_back(Event{sample_off, raw.status, raw.data1, raw.data2});
        }
    }

    if (events_.empty()) {
        return false;
    }

    if (max_eot_tick > prev_tick) {
        elapsed_seconds +=
            (static_cast<double>(max_eot_tick - prev_tick) * current_tempo_us) /
            (static_cast<double>(division) * 1'000'000.0);
    }
    total_samples_ = std::max<std::uint64_t>(
        events_.back().sample_offset + kDefaultSampleRate / 10U,
        static_cast<std::uint64_t>(elapsed_seconds * kSampleRateF));

    loop_ = loop;
    playing_ = true;
    next_event_index_ = 0U;
    current_sample_ = 0U;
    reset_channels_and_voices();
    return true;
}

void MidiSynthesizer::update_channel_pitch(std::uint8_t ch) noexcept {
    channels_[ch].pitch_semitones =
        (static_cast<float>(channels_[ch].pitch_bend) / 8192.0f) * 2.0f;
}

void MidiSynthesizer::release_sustained_on_channel(std::uint8_t ch) noexcept {
    for (auto& v : voices_) {
        if (v.active && v.channel == ch && v.sustained && !v.is_drum) {
            v.sustained = false;
            v.env_stage = 4U;
        }
    }
}

void MidiSynthesizer::all_notes_off_on_channel(std::uint8_t ch, bool immediate) noexcept {
    for (auto& v : voices_) {
        if (!v.active || v.channel != ch) {
            continue;
        }
        if (immediate) {
            v.active = false;
        } else {
            v.sustained = false;
            v.env_stage = 4U;
        }
    }
}

void MidiSynthesizer::trigger_note_off(std::uint8_t ch, std::uint8_t note) noexcept {
    const bool sustain = channels_[ch].sustain;
    for (auto& v : voices_) {
        if (v.active && !v.is_drum && v.channel == ch && v.note == note && v.env_stage != 4U) {
            if (sustain) {
                v.sustained = true;
            } else {
                v.env_stage = 4U;
            }
        }
    }
}

void MidiSynthesizer::trigger_note_on(std::uint8_t ch, std::uint8_t note, std::uint8_t vel) noexcept {
    if (vel == 0U) {
        trigger_note_off(ch, note);
        return;
    }

    const bool is_drum = (ch == 9U);
    if (is_drum && (note == 42U || note == 44U)) {
        // GM Closed/Pedal Hi-Hat chokes any active Open Hi-Hat (note 46).
        for (auto& v : voices_) {
            if (v.active && v.is_drum && v.note == 46U) {
                v.active = false;
            }
        }
    }

    // Re-use matching slot or find free / steal oldest releasing or quietest voice.
    Voice* target = nullptr;
    for (auto& v : voices_) {
        if (!v.active) {
            target = &v;
            break;
        }
    }
    if (target == nullptr) {
        Voice* best_release = nullptr;
        Voice* oldest = &voices_[0];
        for (auto& v : voices_) {
            if (v.env_stage == 4U && (best_release == nullptr || v.env < best_release->env)) {
                best_release = &v;
            }
            if (v.age < oldest->age) {
                oldest = &v;
            }
        }
        target = (best_release != nullptr) ? best_release : oldest;
    }

    target->active = true;
    target->sustained = false;
    target->is_drum = is_drum;
    target->channel = ch;
    target->note = note;
    target->program = channels_[ch].program;
    target->velocity = vel;
    target->env_stage = 1U;
    target->env = 0.0f;
    target->mod_env = 1.0f;
    target->carrier_phase = 0.0f;
    target->mod_phase = 0.0f;
    target->sub_phase = 0.0f;
    target->lfo_phase = 0.0f;
    target->base_freq = note_freq_hz(note, 0.0f);
    target->noise_lp = 0.0f;
    target->age = ++voice_age_counter_;
}

void MidiSynthesizer::handle_midi_event(const Event& ev) noexcept {
    const std::uint8_t hi = ev.status & 0xF0U;
    const std::uint8_t ch = ev.status & 0x0FU;
    ChannelState& state = channels_[ch];

    switch (hi) {
        case 0x80U:
            trigger_note_off(ch, ev.data1 & 0x7FU);
            break;
        case 0x90U:
            trigger_note_on(ch, ev.data1 & 0x7FU, ev.data2 & 0x7FU);
            break;
        case 0xB0U: {
            const std::uint8_t cc = ev.data1 & 0x7FU;
            const std::uint8_t val = ev.data2 & 0x7FU;
            if (cc == 7U) {
                state.volume = val;
            } else if (cc == 10U) {
                state.pan = val;
            } else if (cc == 11U) {
                state.expression = val;
            } else if (cc == 64U) {
                state.sustain = (val >= 64U);
                if (!state.sustain) {
                    release_sustained_on_channel(ch);
                }
            } else if (cc == 120U) {
                all_notes_off_on_channel(ch, true);
            } else if (cc == 121U) {
                state.volume = 100;
                state.expression = 127;
                state.pan = 64;
                state.sustain = false;
                state.pitch_bend = 0;
                update_channel_pitch(ch);
            } else if (cc == 123U) {
                all_notes_off_on_channel(ch, false);
            }
            break;
        }
        case 0xC0U:
            state.program = ev.data1 & 0x7FU;
            break;
        case 0xE0U: {
            const int raw14 = (static_cast<int>(ev.data2 & 0x7FU) << 7) | (ev.data1 & 0x7FU);
            state.pitch_bend = static_cast<std::int16_t>(raw14 - 8192);
            update_channel_pitch(ch);
            break;
        }
        default:
            break;
    }
}

std::size_t MidiSynthesizer::render_frames(float* interleaved_out,
                                           std::size_t frame_count) noexcept {
    if (interleaved_out == nullptr || frame_count == 0U) {
        return 0U;
    }
    if (!playing_ || events_.empty()) {
        std::fill_n(interleaved_out, frame_count * 2U, 0.0f);
        return 0U;
    }

    (void)sine_lut();
    constexpr float kDt = 1.0f / kSampleRateF;
    constexpr float kMasterGain = 0.22f;

    for (std::size_t frame = 0; frame < frame_count; ++frame) {
        if (current_sample_ >= total_samples_) {
            if (loop_) {
                current_sample_ = 0U;
                next_event_index_ = 0U;
                reset_channels_and_voices();
            } else {
                const bool any_active = std::any_of(
                    std::begin(voices_), std::end(voices_), [](const Voice& v) { return v.active; });
                if (!any_active) {
                    playing_ = false;
                    std::fill_n(interleaved_out + frame * 2U, (frame_count - frame) * 2U, 0.0f);
                    return frame;
                }
            }
        }

        while (next_event_index_ < events_.size() &&
               events_[next_event_index_].sample_offset <= current_sample_) {
            handle_midi_event(events_[next_event_index_]);
            ++next_event_index_;
        }

        float mix_l = 0.0f;
        float mix_r = 0.0f;
        for (auto& v : voices_) {
            if (!v.active) {
                continue;
            }
            const ChannelState& ch = channels_[v.channel];
            const float raw = v.is_drum ? synthesize_drum_sample(v, kDt)
                                        : synthesize_melodic_sample(v, ch.pitch_semitones, kDt);
            if (!v.active && raw == 0.0f) {
                continue;
            }

            const float vel_gain = static_cast<float>(v.velocity) / 127.0f;
            const float vol_gain = static_cast<float>(ch.volume) / 127.0f;
            const float expr_gain = static_cast<float>(ch.expression) / 127.0f;
            const float amp = raw * vel_gain * vol_gain * expr_gain;

            const float pan_norm = static_cast<float>(ch.pan) / 127.0f;
            const float gain_l = std::sqrt(std::max(0.0f, 1.0f - pan_norm));
            const float gain_r = std::sqrt(std::max(0.0f, pan_norm));
            mix_l += amp * gain_l;
            mix_r += amp * gain_r;
        }

        const auto soft_limit = [](float x) noexcept {
            const float ax = std::abs(x);
            if (ax <= 0.75f) {
                return x;
            }
            return std::tanh(x);
        };

        interleaved_out[frame * 2U + 0U] = soft_limit(mix_l * kMasterGain);
        interleaved_out[frame * 2U + 1U] = soft_limit(mix_r * kMasterGain);
        ++current_sample_;
    }

    return frame_count;
}

}  // namespace smashset
