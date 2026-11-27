#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/framebuffer.hpp"
#include "core/text_renderer.hpp"
#include "core/types.hpp"

namespace smashset {

/// Portable software Unicode/Japanese outlined text renderer backed by GNU Unifont JP bitmap glyphs.
class SoftwareTextRenderer final : public ITextRenderer {
public:
    SoftwareTextRenderer() = default;

    void draw_outlined_text(Framebuffer& fb,
                            std::int32_t x,
                            std::int32_t y,
                            std::string_view utf8_text,
                            Color32 color,
                            std::optional<Rect> clip_rect = std::nullopt) override;

    [[nodiscard]] std::string_view name() const noexcept override {
        return "SoftwareTextRenderer";
    }

    [[nodiscard]] std::size_t glyph_count() const noexcept;
    [[nodiscard]] bool has_glyph(std::uint32_t codepoint) const noexcept;

private:
    struct CachedText {
        std::string text;
        Color32 color;
        std::int32_t width = 0;
        std::int32_t height = 0;
        std::vector<Color32> pixels;
    };

    [[nodiscard]] const CachedText* find_or_rasterize(std::string_view utf8_text, Color32 color);
    [[nodiscard]] static CachedText rasterize(std::string_view utf8_text, Color32 color);

    std::vector<CachedText> cache_;
    std::size_t evict_cursor_ = 0;
};

}  // namespace smashset
