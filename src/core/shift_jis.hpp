#pragma once

#include <string>
#include <string_view>

namespace smashset {

/// Portable CP932 (Shift-JIS) -> UTF-8 decoder matching Windows Code Page 932 mappings.
[[nodiscard]] std::string decode_shift_jis_to_utf8(std::string_view raw_cp932);

}  // namespace smashset
