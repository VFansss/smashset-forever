#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

#include "core/types.hpp"

namespace smashset {

inline constexpr std::size_t kGameDataByteSize = 13;
inline constexpr std::int32_t kDefaultGameDataVersion = 15;

/// Persistent general settings matching Save/GameData.sav (13 bytes, 0x00407cd0).
struct GameData {
    std::int32_t version = kDefaultGameDataVersion;
    std::int32_t play_time_frames = 0;  ///< Incremented each update tick (0x00407d56).
    bool bgm_enabled = true;
    std::int32_t display_flags = 0;

    /// Matches bit 0 check at 0x004035e0: 0 = Sight Type A ([SPACE]), 1 = Sight Type B ([UP]+[DOWN]).
    [[nodiscard]] bool is_sight_type_b() const noexcept {
        return (display_flags & 1) != 0;
    }

    /// Matches bit 1 check at 0x00403580 enabling lightweight/simple rendering.
    [[nodiscard]] bool is_simple_mode() const noexcept {
        return (display_flags & 2) != 0;
    }

    /// Matches 0x004035a0: toggles bit 0 of display_flags.
    void toggle_sight_type() noexcept {
        display_flags ^= 1;
    }

    /// Matches 0x00408132: toggles BGM enable state.
    void toggle_bgm() noexcept {
        bgm_enabled = !bgm_enabled;
    }

    /// Matches 0x00403540: toggles bit 1 of display_flags.
    void toggle_simple_mode() noexcept {
        display_flags ^= 2;
    }

    bool operator==(const GameData&) const = default;
};

[[nodiscard]] GameData default_game_data() noexcept;
[[nodiscard]] Result<GameData> parse_game_data(std::span<const std::uint8_t> bytes);
[[nodiscard]] std::array<std::uint8_t, kGameDataByteSize> serialize_game_data(
    const GameData& data) noexcept;
[[nodiscard]] Result<GameData> load_game_data_from_file(const std::filesystem::path& path);
[[nodiscard]] Result<bool> save_game_data_to_file(const std::filesystem::path& path,
                                                  const GameData& data);

}  // namespace smashset
