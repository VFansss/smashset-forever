#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

#include "core/types.hpp"

namespace smashset {

struct BmpImage {
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::uint16_t bpp = 0;
    std::vector<Color32> palette;
    std::vector<std::uint8_t> indices;
    std::vector<Color32> pixels;
};

[[nodiscard]] Result<BmpImage> load_bmp_from_bytes(std::span<const std::uint8_t> data);
[[nodiscard]] Result<BmpImage> load_bmp_from_file(const std::filesystem::path& path);

}  // namespace smashset
