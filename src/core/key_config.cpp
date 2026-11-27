#include "core/key_config.hpp"

#include <string>

#include "core/binary_io.hpp"
#include "core/input.hpp"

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
    cfg.p1.up = dik::kUp;
    cfg.p1.down = dik::kDown;
    cfg.p1.left = dik::kLeft;
    cfg.p1.right = dik::kRight;
    cfg.p1.action = {dik::kSpace, dik::kSpace, dik::kSpace, dik::kSpace};

    cfg.p2.up = dik::kA;
    cfg.p2.down = dik::kZ;
    cfg.p2.left = dik::kNumpad4;
    cfg.p2.right = dik::kNumpad6;
    cfg.p2.action = {dik::kNumpadEnter, dik::kNumpadEnter, dik::kNumpadEnter, dik::kNumpadEnter};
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
    auto bytes = detail::read_binary_file(path, "KeyConf");
    if (!bytes.ok()) {
        return Result<KeyConfig>::failure(bytes.error());
    }
    return parse_key_config(bytes.value());
}

Result<bool> save_key_config_to_file(const std::filesystem::path& path, const KeyConfig& config) {
    const auto bytes = serialize_key_config(config);
    return detail::write_binary_file(path, bytes, "KeyConf");
}

}  // namespace smashset
