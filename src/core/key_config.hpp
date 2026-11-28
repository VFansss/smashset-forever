#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

#include "core/types.hpp"

namespace smashset {

inline constexpr std::size_t kKeyConfigByteSize = 16;

/// DirectInput keyboard scancode bindings for one player (8 bytes in KeyConf.sav).
struct PlayerKeyBindings {
    std::uint8_t up = 0;
    std::uint8_t down = 0;
    std::uint8_t left = 0;
    std::uint8_t right = 0;
    std::array<std::uint8_t, 4> action{};

    bool operator==(const PlayerKeyBindings&) const = default;
};

/// 16-byte layout of Save/KeyConf.sav containing Player 1 and Player 2 scancode bindings.
struct KeyConfig {
    PlayerKeyBindings p1;
    PlayerKeyBindings p2;

    bool operator==(const KeyConfig&) const = default;
};

[[nodiscard]] KeyConfig default_key_config() noexcept;
[[nodiscard]] Result<KeyConfig> parse_key_config(std::span<const std::uint8_t> bytes);
[[nodiscard]] std::array<std::uint8_t, kKeyConfigByteSize> serialize_key_config(
    const KeyConfig& config) noexcept;
[[nodiscard]] Result<KeyConfig> load_key_config_from_file(const std::filesystem::path& path);
[[nodiscard]] Result<bool> save_key_config_to_file(const std::filesystem::path& path,
                                                   const KeyConfig& config);

}  // namespace smashset
