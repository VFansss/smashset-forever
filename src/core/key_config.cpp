#include "core/key_config.hpp"

#include <fstream>
#include <string>
#include <vector>

namespace smashset {

namespace {

[[nodiscard]] PlayerKeyBindings decode_player(std::span<const std::uint8_t, 8> raw) noexcept {
    PlayerKeyBindings out;
    out.up = raw[0];
    out.down = raw[1];
    out.left = raw[2];
    out.right = raw[3];
    for (std::size_t i = 0; i < out.action.size(); ++i) {
        out.action[i] = raw[4U + i];
    }
    return out;
}

void encode_player(const PlayerKeyBindings& in, std::span<std::uint8_t, 8> raw) noexcept {
    raw[0] = in.up;
    raw[1] = in.down;
    raw[2] = in.left;
    raw[3] = in.right;
    for (std::size_t i = 0; i < in.action.size(); ++i) {
        raw[4U + i] = in.action[i];
    }
}

}  // namespace

KeyConfig default_key_config() noexcept {
    // Verified default DirectInput scancodes from SmashSet.exe (0x0040bc1d).
    KeyConfig cfg;
    cfg.p1.up = 0xC8U;      // DIK_UP
    cfg.p1.down = 0xD0U;    // DIK_DOWN
    cfg.p1.left = 0xCBU;    // DIK_LEFT
    cfg.p1.right = 0xCDU;   // DIK_RIGHT
    cfg.p1.action = {0x39U, 0x39U, 0x39U, 0x39U};  // DIK_SPACE

    cfg.p2.up = 0x1EU;      // DIK_A
    cfg.p2.down = 0x2CU;    // DIK_Z
    cfg.p2.left = 0x4BU;    // DIK_NUMPAD4
    cfg.p2.right = 0x4DU;   // DIK_NUMPAD6
    cfg.p2.action = {0x9CU, 0x9CU, 0x9CU, 0x9CU};  // DIK_NUMPADENTER
    return cfg;
}

Result<KeyConfig> parse_key_config(std::span<const std::uint8_t> bytes) {
    if (bytes.size() != kKeyConfigByteSize) {
        return Result<KeyConfig>::failure("Invalid KeyConf size (expected 16 bytes, got " +
                                          std::to_string(bytes.size()) + ").");
    }

    KeyConfig cfg;
    cfg.p1 = decode_player(bytes.subspan<0, 8>());
    cfg.p2 = decode_player(bytes.subspan<8, 8>());
    return Result<KeyConfig>::success(cfg);
}

std::array<std::uint8_t, kKeyConfigByteSize> serialize_key_config(
    const KeyConfig& config) noexcept {
    std::array<std::uint8_t, kKeyConfigByteSize> out{};
    const std::span<std::uint8_t, kKeyConfigByteSize> out_span(out);
    encode_player(config.p1, out_span.subspan<0, 8>());
    encode_player(config.p2, out_span.subspan<8, 8>());
    return out;
}

Result<KeyConfig> load_key_config_from_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return Result<KeyConfig>::failure("Failed to open KeyConf file: " + path.string());
    }

    const std::ifstream::pos_type size = file.tellg();
    if (size < 0) {
        return Result<KeyConfig>::failure("Failed to determine KeyConf file size: " +
                                          path.string());
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    file.seekg(0, std::ios::beg);
    if (!bytes.empty() &&
        !file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
        return Result<KeyConfig>::failure("Failed to read KeyConf file: " + path.string());
    }

    return parse_key_config(bytes);
}

}  // namespace smashset
