#include "core/audio_events.hpp"

#include <array>

namespace smashset {

namespace {

constexpr std::array<std::string_view, kMusicTrackCount> kMusicPaths{{
    "Data/MIDI/Title.mid",
    "Data/MIDI/Select.mid",
    "Data/MIDI/Bgm1.mid",
    "Data/MIDI/Bgm2.mid",
    "Data/MIDI/Boss1.mid",
    "Data/MIDI/Boss2.mid",
}};

// Indexed directly by (static_cast<size_t>(SfxId) - 1), matching 0x004418d1.
constexpr std::array<std::string_view, kSfxMaxId> kSfxPaths{{
    "Data/WAVE/Hit1.wav",
    "Data/WAVE/Hit2.wav",
    "Data/WAVE/Hit3.wav",
    "Data/WAVE/Hit4.wav",
    "Data/WAVE/Smash.wav",
    "Data/WAVE/Sight.wav",
    "Data/WAVE/Barrier.wav",
    "Data/WAVE/Damage1.wav",
    "Data/WAVE/Miss.wav",
    "Data/WAVE/Break1.wav",
    "Data/WAVE/Break2.wav",
    "Data/WAVE/Bomb1.wav",
    "Data/WAVE/Bomb2.wav",
    "Data/WAVE/Clear.wav",
    "Data/WAVE/GameOver.wav",
    "Data/WAVE/Baw.wav",
    "Data/WAVE/Reflection.wav",
    "Data/WAVE/Drop.wav",
    "Data/WAVE/Count.wav",
    "Data/WAVE/Start.wav",
    "Data/WAVE/AllClear.wav",
    "Data/WAVE/GetKeyItem.wav",
    "Data/WAVE/KeyItem.wav",
    "Data/WAVE/Pi.wav",
    "Data/WAVE/Select.wav",
    "Data/WAVE/Cat1.wav",
    "Data/WAVE/Cat2.wav",
    "Data/WAVE/Poko.wav",
    "Data/WAVE/MachineGun.wav",
    "Data/WAVE/Bullet.wav",
    "Data/WAVE/Pinch.wav",
    "Data/WAVE/ItemOpen.wav",
    "Data/WAVE/Item_Barrier.wav",
    "Data/WAVE/Item_Recover1.wav",
    "Data/WAVE/Item_Recover3.wav",
    "Data/WAVE/Item_Quick.wav",
    "Data/WAVE/Item_Long.wav",
    "Data/WAVE/Item_MachineGun.wav",
    "Data/WAVE/Item_Death.wav",
    "Data/WAVE/Item_Damage1.wav",
    "Data/WAVE/Item_Damage3.wav",
    "Data/WAVE/Item_Slow.wav",
    "Data/WAVE/Item_Short.wav",
    "Data/WAVE/Item_Blind.wav",
    "Data/WAVE/Item_Switch.wav",
    "Data/WAVE/Item_Stop.wav",
    "Data/WAVE/Item_Lock.wav",
    "Data/WAVE/KeyItem_Pass.wav",
    "Data/WAVE/KeyItem_Init.wav",
    "Data/WAVE/KeyItem_Clean.wav",
    "Data/WAVE/KeyItemReflection.wav",
}};

}  // namespace

std::string_view music_track_relative_path(MusicTrack track) noexcept {
    const auto idx = static_cast<std::size_t>(track);
    if (idx >= kMusicPaths.size()) {
        return {};
    }
    return kMusicPaths[idx];
}

std::string_view sfx_relative_path(SfxId id) noexcept {
    const auto raw = static_cast<std::size_t>(id);
    if (raw < kSfxMinId || raw > kSfxMaxId) {
        return {};
    }
    return kSfxPaths[raw - kSfxMinId];
}

}  // namespace smashset
