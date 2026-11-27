#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace smashset::detail {

[[nodiscard]] std::size_t unifont_jp_uncompressed_size() noexcept;
[[nodiscard]] std::span<const std::uint8_t> unifont_jp_deflate_bytes() noexcept;

}  // namespace smashset::detail
