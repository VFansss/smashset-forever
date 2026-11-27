#pragma once

#include <memory>

#include "core/text_renderer.hpp"

namespace smashset::platform {

[[nodiscard]] std::unique_ptr<ITextRenderer> create_platform_text_renderer();

}  // namespace smashset::platform
