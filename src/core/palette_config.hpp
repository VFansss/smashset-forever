#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "core/types.hpp"

namespace smashset {

struct StageStyle {
    std::string name;
    std::vector<std::int32_t> bk_normal;
    std::vector<std::int32_t> bk_hard;
    std::vector<std::int32_t> bk_bomb;
    std::vector<std::int32_t> fl_normal;
    std::vector<std::int32_t> wall;
};

[[nodiscard]] Result<std::vector<StageStyle>> parse_palette_config(std::string_view raw_bytes);
[[nodiscard]] Result<std::vector<StageStyle>> load_palette_config(const std::filesystem::path& path);

}  // namespace smashset
