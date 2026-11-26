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
    std::int32_t play_flags = 0;
    bool bgm_enabled = true;
    std::int32_t display_flags = 0;

    /// Matches bit 1 check at 0x00403580 enabling lightweight/simple rendering.
    [[nodiscard]] bool is_simple_mode() const noexcept {
        return (display_flags & 2) != 0;
    }

    bool operator==(const GameData&) const = default;
};

[[nodiscard]] GameData default_game_data() noexcept;
[[nodiscard]] Result<GameData> parse_game_data(std::span<const std::uint8_t> bytes);
[[nodiscard]] std::array<std::uint8_t, kGameDataByteSize> serialize_game_data(
    const GameData& data) noexcept;
[[nodiscard]] Result<GameData> load_game_data_from_file(const std::filesystem::path& path);

}  // namespace smashset
