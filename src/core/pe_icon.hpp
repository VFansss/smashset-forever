#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

#include "core/types.hpp"

namespace smashset {

struct DecodedIcon {
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::vector<Color32> pixels;  // Top-down RGBA8888.

    [[nodiscard]] bool valid() const noexcept {
        return width > 0 && height > 0 &&
               pixels.size() ==
                   static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    }
};

/// Extracts the largest RT_ICON from a Windows PE32 executable buffer (.rsrc directory).
[[nodiscard]] Result<DecodedIcon> extract_pe_icon_from_bytes(
    std::span<const std::uint8_t> pe_bytes);

/// Convenience wrapper reading a PE32 executable from disk and decoding its main icon.
[[nodiscard]] Result<DecodedIcon> extract_pe_icon_from_file(const std::filesystem::path& exe_path);

}  // namespace smashset
