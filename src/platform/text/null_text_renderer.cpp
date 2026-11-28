#include "core/software_text_renderer.hpp"
#include "platform/text/text_renderer_factory.hpp"

#ifndef _WIN32

namespace smashset::platform {

std::unique_ptr<ITextRenderer> create_platform_text_renderer() {
    return std::make_unique<smashset::SoftwareTextRenderer>();
}

}  // namespace smashset::platform

#endif
