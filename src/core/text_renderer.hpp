#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "core/framebuffer.hpp"
#include "core/types.hpp"

namespace smashset {

/// Platform abstraction for rendering outlined UI text (e.g. Win32 GDI MS Gothic for 1:1 parity).
class ITextRenderer {
public:
    virtual ~ITextRenderer() = default;

    virtual void draw_outlined_text(Framebuffer& fb,
                                    std::int32_t x,
                                    std::int32_t y,
                                    std::string_view utf8_text,
                                    Color32 color,
                                    std::optional<Rect> clip_rect = std::nullopt) = 0;

    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
};

}  // namespace smashset
