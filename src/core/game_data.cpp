#include "core/game_data.hpp"

#include <string>

#include "core/binary_io.hpp"

namespace smashset {

GameData default_game_data() noexcept {
    return GameData{};
}

Result<GameData> parse_game_data(std::span<const std::uint8_t> bytes) {
    if (bytes.size() != kGameDataByteSize) {
        return Result<GameData>::failure("Invalid GameData size (expected 13 bytes, got " +
                                         std::to_string(bytes.size()) + ").");
    }

    GameData out;
    out.version = detail::read_le_i32(bytes, 0U);
    out.play_time_frames = detail::read_le_i32(bytes, 4U);
    out.bgm_enabled = (bytes[8U] != 0U);
    out.display_flags = detail::read_le_i32(bytes, 9U);
    // Out-of-range display_flags (> 3 or negative) reset to 0 per 0x00407e5d.
    if (static_cast<std::uint32_t>(out.display_flags) > 3U) {
        out.display_flags = 0;
    }
    return Result<GameData>::success(out);
}

std::array<std::uint8_t, kGameDataByteSize> serialize_game_data(const GameData& data) noexcept {
    std::array<std::uint8_t, kGameDataByteSize> out{};
    const std::span<std::uint8_t> out_span(out);
    detail::write_le_i32(out_span, 0U, data.version);
    detail::write_le_i32(out_span, 4U, data.play_time_frames);
    out[8U] = data.bgm_enabled ? 1U : 0U;
    detail::write_le_i32(out_span, 9U, data.display_flags);
    return out;
}

Result<GameData> load_game_data_from_file(const std::filesystem::path& path) {
    auto bytes = detail::read_binary_file(path, "GameData");
    if (!bytes.ok()) {
        return Result<GameData>::failure(bytes.error());
    }
    return parse_game_data(bytes.value());
}

Result<bool> save_game_data_to_file(const std::filesystem::path& path, const GameData& data) {
    const auto bytes = serialize_game_data(data);
    return detail::write_binary_file(path, bytes, "GameData");
}

}  // namespace smashset
