#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <vector>

#include "core/audio_events.hpp"
#include "core/binary_io.hpp"
#include "core/midi_synth.hpp"
#include "test_harness.hpp"

namespace {

void push_be16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

void push_be32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

void push_le16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
}

void push_le32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

void push_fourcc(std::vector<std::uint8_t>& out, std::string_view tag) {
    for (std::size_t i = 0; i < 4U; ++i) {
        out.push_back(static_cast<std::uint8_t>(tag[i]));
    }
}

void push_fixed_str20(std::vector<std::uint8_t>& out, std::string_view text) {
    for (std::size_t i = 0; i < 20U; ++i) {
        out.push_back(i < text.size() ? static_cast<std::uint8_t>(text[i]) : 0U);
    }
}

void push_riff_chunk(std::vector<std::uint8_t>& out,
                     std::string_view fourcc,
                     const std::vector<std::uint8_t>& payload) {
    push_fourcc(out, fourcc);
    push_le32(out, static_cast<std::uint32_t>(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
    if ((payload.size() & 1U) != 0U) {
        out.push_back(0U);
    }
}

void push_riff_list(std::vector<std::uint8_t>& out,
                    std::string_view list_type,
                    const std::vector<std::uint8_t>& children) {
    push_fourcc(out, "LIST");
    push_le32(out, static_cast<std::uint32_t>(4U + children.size()));
    push_fourcc(out, list_type);
    out.insert(out.end(), children.begin(), children.end());
}

[[nodiscard]] std::vector<std::uint8_t> build_synthetic_smf() {
    std::vector<std::uint8_t> track = {
        0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20,  // Tempo = 500000 us (120 BPM)
        0x00, 0xB0, 0, 1,                           // Roland GS Bank Select MSB = 1 (Variation)
        0x00, 0xB0, 32, 0,                          // GS Map LSB = 0 (must not become bank 128)
        0x00, 0xC0, 80,                             // Program 80 (Square Lead) on Ch 0
        0x00, 0xB0, 91, 80,                         // Reverb send = 80
        0x00, 0xB0, 10, 32,                         // Pan left-ish
        0x00, 0xB9, 91, 64,                         // Reverb send on Ch 9
        0x00, 0xC9, 25,                             // TR-808 Drum Kit on Ch 9
        0x00, 0x90, 69, 110,                        // Note On A4 on Ch 0
        0x00, 0x99, 36, 120,                        // Kick drum on Ch 9
        0x30, 0x80, 69, 0,                          // After 48 ticks, Note Off A4
        0x00, 0x90, 72, 100,                        // Note On C5
        0x30, 0x90, 72, 0,                          // Note Off via vel=0
        0x00, 0xFF, 0x2F, 0x00,                     // End of track
    };

    std::vector<std::uint8_t> smf = {'M', 'T', 'h', 'd'};
    push_be32(smf, 6U);
    push_be16(smf, 0U);
    push_be16(smf, 1U);
    push_be16(smf, 96U);
    smf.insert(smf.end(), {'M', 'T', 'r', 'k'});
    push_be32(smf, static_cast<std::uint32_t>(track.size()));
    smf.insert(smf.end(), track.begin(), track.end());
    return smf;
}

/// Builds a minimal compliant SF2 (`RIFF` `sfbk`) fixture in memory with 4 presets:
/// (0, 0) Piano, (1, 80) GS Var Lead, (128, 25) TR-808 Kit, and (128, 0) Standard Kit.
[[nodiscard]] std::vector<std::uint8_t> build_synthetic_sf2() {
    // 1. Sample PCM data (`smpl`): 100-sample sine cycle (~441 Hz @ 44100 Hz) + 46 zero tail samples.
    constexpr std::uint32_t kLoopFrames = 100U;
    constexpr std::uint32_t kTailFrames = 46U;
    std::vector<std::uint8_t> smpl;
    smpl.reserve((kLoopFrames + kTailFrames) * 2U);
    constexpr double kTwoPi = 6.28318530717958647692;
    for (std::uint32_t i = 0; i < kLoopFrames; ++i) {
        const double phase = static_cast<double>(i) / static_cast<double>(kLoopFrames);
        const auto sample = static_cast<std::int16_t>(std::sin(kTwoPi * phase) * 20000.0);
        push_le16(smpl, static_cast<std::uint16_t>(sample));
    }
    for (std::uint32_t i = 0; i < kTailFrames; ++i) {
        push_le16(smpl, 0U);
    }

    // 2. INFO list
    std::vector<std::uint8_t> ifil;
    push_le16(ifil, 2U);
    push_le16(ifil, 1U);
    std::vector<std::uint8_t> isng = {'E', 'M', 'U', '8', '0', '0', '0', 0};
    std::vector<std::uint8_t> inam = {'T', 'e', 's', 't', 'G', 'S', 'S', 'F', '2', 0};
    std::vector<std::uint8_t> info_children;
    push_riff_chunk(info_children, "ifil", ifil);
    push_riff_chunk(info_children, "isng", isng);
    push_riff_chunk(info_children, "INAM", inam);

    // 3. sdta list
    std::vector<std::uint8_t> sdta_children;
    push_riff_chunk(sdta_children, "smpl", smpl);

    // 4. pdta hydra subchunks: 4 presets -> 4 preset bags -> 4 preset gens,
    //    1 instrument -> 1 inst bag -> 2 inst gens (sampleModes + sampleID), 1 sample header.
    struct PresetSpec {
        std::string_view name;
        std::uint16_t preset;
        std::uint16_t bank;
    };
    const std::array<PresetSpec, 4> presets = {{
        {"Sine GM0", 0U, 0U},
        {"Sine GS80", 80U, 1U},
        {"Kit 808", 25U, 128U},
        {"Kit Std", 0U, 128U},
    }};

    std::vector<std::uint8_t> phdr;
    std::vector<std::uint8_t> pbag;
    std::vector<std::uint8_t> pgen;
    for (std::uint16_t i = 0; i < presets.size(); ++i) {
        push_fixed_str20(phdr, presets[i].name);
        push_le16(phdr, presets[i].preset);
        push_le16(phdr, presets[i].bank);
        push_le16(phdr, i);  // wPresetBagNdx
        push_le32(phdr, 0U);
        push_le32(phdr, 0U);
        push_le32(phdr, 0U);

        push_le16(pbag, i);  // wGenNdx
        push_le16(pbag, 0U);

        push_le16(pgen, 41U);  // instrument generator opcode
        push_le16(pgen, 0U);   // instrument index 0
    }
    // Terminal EOP, pbag, pmod, pgen sentinels
    push_fixed_str20(phdr, "EOP");
    push_le16(phdr, 0U);
    push_le16(phdr, 0U);
    push_le16(phdr, static_cast<std::uint16_t>(presets.size()));
    push_le32(phdr, 0U);
    push_le32(phdr, 0U);
    push_le32(phdr, 0U);

    push_le16(pbag, static_cast<std::uint16_t>(presets.size()));
    push_le16(pbag, 0U);

    std::vector<std::uint8_t> pmod(10U, 0U);
    push_le32(pgen, 0U);

    std::vector<std::uint8_t> inst;
    push_fixed_str20(inst, "TestInst");
    push_le16(inst, 0U);
    push_fixed_str20(inst, "EOI");
    push_le16(inst, 1U);

    std::vector<std::uint8_t> ibag;
    push_le16(ibag, 0U);
    push_le16(ibag, 0U);
    push_le16(ibag, 2U);
    push_le16(ibag, 0U);

    std::vector<std::uint8_t> imod(10U, 0U);

    std::vector<std::uint8_t> igen;
    push_le16(igen, 54U);  // sampleModes = continuous loop (1)
    push_le16(igen, 1U);
    push_le16(igen, 53U);  // sampleID = 0 (must be last in zone)
    push_le16(igen, 0U);
    push_le32(igen, 0U);   // terminal generator

    std::vector<std::uint8_t> shdr;
    push_fixed_str20(shdr, "SineSample");
    push_le32(shdr, 0U);                    // dwStart
    push_le32(shdr, kLoopFrames);           // dwEnd
    push_le32(shdr, 0U);                    // dwStartloop
    push_le32(shdr, kLoopFrames);           // dwEndloop
    push_le32(shdr, 44100U);                // dwSampleRate
    shdr.push_back(69U);                    // byOriginalPitch (A4)
    shdr.push_back(0U);                     // chCorrection
    push_le16(shdr, 0U);                    // wSampleLink
    push_le16(shdr, 1U);                    // monoSample
    // Terminal EOS (46 zero bytes)
    shdr.resize(shdr.size() + 46U, 0U);

    std::vector<std::uint8_t> pdta_children;
    push_riff_chunk(pdta_children, "phdr", phdr);
    push_riff_chunk(pdta_children, "pbag", pbag);
    push_riff_chunk(pdta_children, "pmod", pmod);
    push_riff_chunk(pdta_children, "pgen", pgen);
    push_riff_chunk(pdta_children, "inst", inst);
    push_riff_chunk(pdta_children, "ibag", ibag);
    push_riff_chunk(pdta_children, "imod", imod);
    push_riff_chunk(pdta_children, "igen", igen);
    push_riff_chunk(pdta_children, "shdr", shdr);

    std::vector<std::uint8_t> body;
    push_riff_list(body, "INFO", info_children);
    push_riff_list(body, "sdta", sdta_children);
    push_riff_list(body, "pdta", pdta_children);

    std::vector<std::uint8_t> sf2;
    push_fourcc(sf2, "RIFF");
    push_le32(sf2, static_cast<std::uint32_t>(4U + body.size()));
    push_fourcc(sf2, "sfbk");
    sf2.insert(sf2.end(), body.begin(), body.end());
    return sf2;
}

}  // namespace

TEST_CASE("MidiSynthesizer parses synthetic SMF, synthesizes bounded PCM, and loops seamlessly") {
    smashset::MidiSynthesizer synth;
    CHECK(!synth.load_from_memory({}, true));

    const auto smf = build_synthetic_smf();
    REQUIRE(synth.load_from_memory(smf, true));
    CHECK(synth.is_playing());
    CHECK(!synth.has_soundfont());
    CHECK(synth.total_samples() > 0U);

    std::vector<float> buf(4096U * 2U, 0.0f);
    float peak = 0.0f;
    const std::size_t rounds = static_cast<std::size_t>(synth.total_samples() / 4096U) + 3U;
    for (std::size_t r = 0; r < rounds; ++r) {
        const std::size_t n = synth.render_frames(buf.data(), 4096U);
        CHECK(n == 4096U);
        for (const float s : buf) {
            CHECK(std::isfinite(s));
            CHECK(s >= -1.0f);
            CHECK(s <= 1.0f);
            peak = std::max(peak, std::abs(s));
        }
    }
    CHECK(peak > 0.02f);
    CHECK(synth.is_playing());

    // One-shot mode stops cleanly after finishing tail.
    REQUIRE(synth.load_from_memory(smf, false));
    for (std::size_t r = 0; r < rounds + 4U && synth.is_playing(); ++r) {
        (void)synth.render_frames(buf.data(), 4096U);
    }
    CHECK(!synth.is_playing());
}

TEST_CASE("MidiSynthesizer loads SoundFont via TinySoundFont, handles GS banks/drums, and hot-swaps mid-track") {
    smashset::MidiSynthesizer synth;
    CHECK(!synth.load_soundfont_from_memory({}));
    const std::vector<std::uint8_t> corrupt = {'R', 'I', 'F', 'F', 4, 0, 0, 0, 'B', 'A', 'D', '!'};
    CHECK(!synth.load_soundfont_from_memory(corrupt));
    CHECK(!synth.has_soundfont());

    const auto smf = build_synthetic_smf();
    const auto sf2 = build_synthetic_sf2();
    REQUIRE(synth.load_from_memory(smf, true));

    // Render initial block on built-in 64-voice synth, then hot-swap SoundFont mid-playback.
    std::vector<float> pcm(4096U * 2U, 0.0f);
    CHECK(synth.render_frames(pcm.data(), 4096U) == 4096U);
    CHECK(!synth.has_soundfont());

    REQUIRE(synth.load_soundfont_from_memory(sf2));
    CHECK(synth.has_soundfont());
    CHECK(synth.soundfont_preset_count() == 4);
    CHECK(synth.is_playing());

    // Render multiple buffers through wraparound using TinySoundFont + stereo reverb.
    float peak = 0.0f;
    const std::size_t rounds = static_cast<std::size_t>(synth.total_samples() / 4096U) + 3U;
    for (std::size_t r = 0; r < rounds; ++r) {
        CHECK(synth.render_frames(pcm.data(), 4096U) == 4096U);
        for (const float s : pcm) {
            CHECK(std::isfinite(s));
            CHECK(s >= -1.0f);
            CHECK(s <= 1.0f);
            peak = std::max(peak, std::abs(s));
        }
    }
    CHECK(peak > 0.01f);
    CHECK(synth.is_playing());

    // Test unload fallback mid-track and one-shot completion with SoundFont loaded.
    synth.unload_soundfont();
    CHECK(!synth.has_soundfont());
    CHECK(synth.render_frames(pcm.data(), 2048U) == 2048U);

    REQUIRE(synth.load_soundfont_from_memory(sf2));
    REQUIRE(synth.load_from_memory(smf, false));
    for (std::size_t r = 0; r < rounds + 64U && synth.is_playing(); ++r) {
        (void)synth.render_frames(pcm.data(), 4096U);
    }
    CHECK(!synth.is_playing());
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("MidiSynthesizer decodes and renders all 6 local SmashSet MIDI files without distortion") {
    const std::filesystem::path data_root =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles";
    if (!std::filesystem::exists(data_root / "Data" / "MIDI")) {
        std::cout << "  [SKIP] _original_gamefiles/Data/MIDI not present.\n";
        return;
    }

    smashset::MidiSynthesizer synth;
    const auto sf2 = build_synthetic_sf2();
    std::vector<float> pcm(4096U * 2U, 0.0f);

    for (std::size_t m = 0; m < smashset::kMusicTrackCount; ++m) {
        const auto rel = smashset::music_track_relative_path(static_cast<smashset::MusicTrack>(m));
        const auto bytes = smashset::detail::read_binary_file(data_root / rel, "midi");
        REQUIRE(bytes.ok());

        // Built-in 64-voice GS synth
        synth.unload_soundfont();
        REQUIRE(synth.load_from_memory(bytes.value(), true));
        float peak = 0.0f;
        for (int b = 0; b < 25; ++b) {
            CHECK(synth.render_frames(pcm.data(), 4096U) == 4096U);
            for (const float s : pcm) {
                CHECK(std::isfinite(s));
                CHECK(s >= -1.0f);
                CHECK(s <= 1.0f);
                peak = std::max(peak, std::abs(s));
            }
        }
        CHECK(peak > 0.01f);

        // TinySoundFont GS backend
        REQUIRE(synth.load_soundfont_from_memory(sf2));
        REQUIRE(synth.load_from_memory(bytes.value(), true));
        float sf_peak = 0.0f;
        for (int b = 0; b < 25; ++b) {
            CHECK(synth.render_frames(pcm.data(), 4096U) == 4096U);
            for (const float s : pcm) {
                CHECK(std::isfinite(s));
                CHECK(s >= -1.0f);
                CHECK(s <= 1.0f);
                sf_peak = std::max(sf_peak, std::abs(s));
            }
        }
        CHECK(sf_peak > 0.01f);
    }
}
#endif
