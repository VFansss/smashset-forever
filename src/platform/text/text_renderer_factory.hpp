#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "core/text_renderer.hpp"

namespace smashset::platform {

[[nodiscard]] std::unique_ptr<ITextRenderer> create_platform_text_renderer();
[[nodiscard]] std::string decode_shift_jis_to_utf8(std::string_view raw_cp932);

}  // namespace smashset::platform
