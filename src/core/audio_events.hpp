#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace smashset {

inline constexpr std::size_t kMusicTrackCount = 6;
inline constexpr std::size_t kSfxMinId = 1;
inline constexpr std::size_t kSfxMaxId = 51;

/// MIDI BGM slots verified from LoadAllResources (0x004418d1).
enum class MusicTrack : std::uint8_t {
    Title = 0,
    Select = 1,
    Bgm1 = 2,
    Bgm2 = 3,
    Boss1 = 4,
    Boss2 = 5,
};

/// WAV SFX slots (1..51) verified from LoadAllResources (0x004418d1).
enum class SfxId : std::uint8_t {
    Hit1 = 1,
    Hit2 = 2,
    Hit3 = 3,
    Hit4 = 4,
    Smash = 5,
    Sight = 6,
    Barrier = 7,
    Damage1 = 8,
    Miss = 9,
    Break1 = 10,
    Break2 = 11,
    Bomb1 = 12,
    Bomb2 = 13,
    Clear = 14,
    GameOver = 15,
    Baw = 16,
    Reflection = 17,
    Drop = 18,
    Count = 19,
    Start = 20,
    AllClear = 21,
    GetKeyItem = 22,
    KeyItem = 23,
    Pi = 24,
    Select = 25,
    Cat1 = 26,
    Cat2 = 27,
    Poko = 28,
    MachineGun = 29,
    Bullet = 30,
    Pinch = 31,
    ItemOpen = 32,
    ItemBarrier = 33,
    ItemRecover1 = 34,
    ItemRecover3 = 35,
    ItemQuick = 36,
    ItemLong = 37,
    ItemMachineGun = 38,
    ItemDeath = 39,
    ItemDamage1 = 40,
    ItemDamage3 = 41,
    ItemSlow = 42,
    ItemShort = 43,
    ItemBlind = 44,
    ItemSwitch = 45,
    ItemStop = 46,
    ItemLock = 47,
    KeyItemPass = 48,
    KeyItemInit = 49,
    KeyItemClean = 50,
    KeyItemReflection = 51,
};

enum class AudioCommandType : std::uint8_t {
    PlayMusic,
    StopMusic,
    PlaySfx,
};

/// Pure simulation-emitted audio event executed by the platform layer.
struct AudioCommand {
    AudioCommandType type = AudioCommandType::PlaySfx;
    MusicTrack music_track = MusicTrack::Title;
    bool loop = false;
    SfxId sfx_id = SfxId::Select;

    [[nodiscard]] static constexpr AudioCommand play_music(MusicTrack track,
                                                           bool should_loop = true) noexcept {
        return AudioCommand{AudioCommandType::PlayMusic, track, should_loop, SfxId::Select};
    }

    [[nodiscard]] static constexpr AudioCommand stop_music() noexcept {
        return AudioCommand{AudioCommandType::StopMusic, MusicTrack::Title, false, SfxId::Select};
    }

    [[nodiscard]] static constexpr AudioCommand play_sfx(SfxId id) noexcept {
        return AudioCommand{AudioCommandType::PlaySfx, MusicTrack::Title, false, id};
    }

    bool operator==(const AudioCommand&) const = default;
};

[[nodiscard]] std::string_view music_track_relative_path(MusicTrack track) noexcept;
[[nodiscard]] std::string_view sfx_relative_path(SfxId id) noexcept;

}  // namespace smashset
