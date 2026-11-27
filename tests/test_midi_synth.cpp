#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>

#include "core/audio_events.hpp"
#include "core/binary_io.hpp"
#include "core/midi_synth.hpp"
#include "test_harness.hpp"

namespace {

void push_be32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

void push_be16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

[[nodiscard]] std::vector<std::uint8_t> build_synthetic_smf() {
    std::vector<std::uint8_t> track = {
        0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20,  // Tempo = 500000 us (120 BPM)
        0x00, 0xC0, 80,                             // Program 80 (Square Lead) on Ch 0
        0x00, 0xB0, 10, 32,                         // Pan left-ish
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

}  // namespace

TEST_CASE("MidiSynthesizer parses synthetic SMF, synthesizes bounded PCM, and loops seamlessly") {
    smashset::MidiSynthesizer synth;
    CHECK(!synth.load_from_memory({}, true));

    const auto smf = build_synthetic_smf();
    REQUIRE(synth.load_from_memory(smf, true));
    CHECK(synth.is_playing());
    CHECK(synth.total_samples() > 0U);

    std::vector<float> buf(4096U * 2U, 0.0f);
    float peak = 0.0f;
    // Step more than full loop duration to exercise wraparound.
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

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("MidiSynthesizer decodes and renders all 6 local SmashSet MIDI files without distortion") {
    const std::filesystem::path data_root =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles";
    if (!std::filesystem::exists(data_root / "Data" / "MIDI")) {
        std::cout << "  [SKIP] _original_gamefiles/Data/MIDI not present.\n";
        return;
    }

    smashset::MidiSynthesizer synth;
    std::vector<float> pcm(4096U * 2U, 0.0f);
    for (std::size_t m = 0; m < smashset::kMusicTrackCount; ++m) {
        const auto rel = smashset::music_track_relative_path(static_cast<smashset::MusicTrack>(m));
        const auto bytes = smashset::detail::read_binary_file(data_root / rel, "midi");
        REQUIRE(bytes.ok());
        REQUIRE(synth.load_from_memory(bytes.value(), true));

        // SmashSet MIDI tracks include a 1-bar (~0.67s-1.50s) GM setup lead-in; render ~2.3s.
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
    }
}
#endif
