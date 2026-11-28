#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/bitmap_font.hpp"
#include "core/framebuffer.hpp"
#include "core/text_renderer.hpp"
#include "core/types.hpp"

namespace smashset {

/// Text color indices matching SmashSet's CMessageLog palette (0x0044cc6c).
enum class TextColor : std::uint8_t {
    White = 0,
    Red = 1,
    Green = 2,
    LightBlue = 3,
    Yellow = 4,
    Magenta = 5,
    Cyan = 6,
    Gray = 7,
};

[[nodiscard]] Color32 text_color_rgb(TextColor color) noexcept;

/// Scrolling 7-line description panel at (10, 318) matching CMessageLog (0x004475b0).
class MessageLog {
public:
    static constexpr std::int32_t kPanelX = 10;
    static constexpr std::int32_t kPanelY = 318;
    static constexpr std::int32_t kPanelWidth = 400;
    static constexpr std::size_t kVisibleLines = 7;
    static constexpr std::int32_t kLinePitch = 22;
    static constexpr std::int32_t kPanelHeight = static_cast<std::int32_t>(kVisibleLines) * kLinePitch;

    struct Line {
        std::string text;
        TextColor color = TextColor::White;
    };

    MessageLog();

    void clear();
    void push_line(std::string text, TextColor color = TextColor::White);
    void push_blank_lines(std::size_t count);
    void tick() noexcept;
    void render(Framebuffer& fb,
                const BitmapFont& fallback_font,
                ITextRenderer* text_renderer = nullptr) const noexcept;

    [[nodiscard]] const std::vector<Line>& lines() const noexcept { return lines_; }
    [[nodiscard]] double scroll_offset() const noexcept { return scroll_offset_; }

private:
    std::vector<Line> lines_;
    double scroll_offset_ = 0.0;
};

}  // namespace smashset
