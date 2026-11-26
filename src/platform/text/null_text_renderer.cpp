#include "platform/text/text_renderer_factory.hpp"

#ifndef _WIN32

namespace smashset::platform {

std::unique_ptr<ITextRenderer> create_platform_text_renderer() {
    return nullptr;
}

std::string decode_shift_jis_to_utf8(std::string_view raw_cp932) {
    // Non-Windows fallback preserves ASCII bytes until a portable Shift-JIS decoder is added.
    return std::string(raw_cp932);
}

}  // namespace smashset::platform

#endif
