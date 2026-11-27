#pragma once

#include <cstdint>
#include <span>

namespace smashset {

/// Returns embedded ZIP bytes when built via opt-in `--private-bundle`, or empty span in public builds.
[[nodiscard]] std::span<const std::uint8_t> embedded_private_bundle_bytes() noexcept;

/// True only when an opt-in private bundle translation unit was linked at build time.
[[nodiscard]] bool is_private_bundle_enabled() noexcept;

}  // namespace smashset
