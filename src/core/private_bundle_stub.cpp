#include "core/private_bundle.hpp"

namespace smashset {

std::span<const std::uint8_t> embedded_private_bundle_bytes() noexcept {
    return {};
}

bool is_private_bundle_enabled() noexcept {
    return false;
}

}  // namespace smashset
