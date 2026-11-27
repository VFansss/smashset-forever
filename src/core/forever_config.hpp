#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#include "core/types.hpp"
#include "translations/text_keys.hpp"

namespace smashset {

inline constexpr std::int32_t kDefaultForeverConfigVersion = 1;

/// Engine-only settings persisted to Save/forever.dat without altering original .sav files.
struct ForeverConfig {
    std::int32_t format_version = kDefaultForeverConfigVersion;
    Language language = Language::English;
    bool fullscreen = false;

    bool operator==(const ForeverConfig&) const = default;
};

[[nodiscard]] ForeverConfig default_forever_config() noexcept;
[[nodiscard]] Result<ForeverConfig> parse_forever_config(std::string_view raw_text);
[[nodiscard]] std::string serialize_forever_config(const ForeverConfig& cfg);
[[nodiscard]] Result<ForeverConfig> load_forever_config_from_file(const std::filesystem::path& path);
[[nodiscard]] Result<bool> save_forever_config_to_file(const std::filesystem::path& path,
                                                       const ForeverConfig& cfg);

}  // namespace smashset
