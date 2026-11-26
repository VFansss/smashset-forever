#pragma once

#include <filesystem>
#include <optional>
#include <string_view>

#include "core/types.hpp"

namespace smashset {

struct AssetReport {
    std::filesystem::path data_root;
    bool has_bmp_dir = false;
    bool has_wave_dir = false;
    bool has_midi_dir = false;
};

class AssetLocator {
public:
    explicit AssetLocator(std::filesystem::path data_root);

    [[nodiscard]] const std::filesystem::path& data_root() const noexcept { return data_root_; }

    [[nodiscard]] static std::optional<std::filesystem::path> discover_data_root(
        std::optional<std::filesystem::path> cli_override,
        std::optional<std::filesystem::path> env_override,
        const std::filesystem::path& working_dir);

    [[nodiscard]] std::optional<std::filesystem::path> resolve(std::string_view relative_path) const;
    [[nodiscard]] Result<AssetReport> validate_layout() const;

private:
    std::filesystem::path data_root_;
};

}  // namespace smashset
