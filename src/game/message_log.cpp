#include "game/message_log.hpp"

#include <array>
#include <utility>

namespace smashset {

Color32 text_color_rgb(TextColor color) noexcept {
    // Verified BGR-to-RGB conversion of 0x0044cc6c COLORREF table.
    constexpr std::array<Color32, 8> kPalette{{
        Color32{255, 255, 255, 255},  // White (0xFFFFFF)
        Color32{255, 100, 100, 255},  // Red (0x6464FF)
        Color32{100, 255, 100, 255},  // Green (0x64FF64)
        Color32{120, 140, 255, 255},  // LightBlue (0xFF8C78)
        Color32{255, 255, 100, 255},  // Yellow (0x64FFFF)
        Color32{255, 100, 255, 255},  // Magenta (0xFF64FF)
        Color32{100, 255, 255, 255},  // Cyan (0xFFFF64)
        Color32{160, 160, 160, 255},  // Gray (0xA0A0A0)
    }};
    const auto idx = static_cast<std::size_t>(color);
    return idx < kPalette.size() ? kPalette[idx] : kPalette[0];
}

MessageLog::MessageLog() {
    clear();
}

void MessageLog::clear() {
    lines_.assign(kVisibleLines, Line{});
    scroll_offset_ = 0.0;
}

void MessageLog::push_line(std::string text, TextColor color) {
    lines_.push_back(Line{std::move(text), color});
}

void MessageLog::push_blank_lines(std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        lines_.push_back(Line{});
    }
}

void MessageLog::tick() noexcept {
    if (lines_.size() <= kVisibleLines) {
        scroll_offset_ = 0.0;
        return;
    }

    const double speed = static_cast<double>(lines_.size() - kVisibleLines) * 1.5;
    scroll_offset_ -= speed;
    while (scroll_offset_ <= -static_cast<double>(kLinePitch) && lines_.size() > kVisibleLines) {
        lines_.erase(lines_.begin());
        scroll_offset_ += static_cast<double>(kLinePitch);
    }
    if (lines_.size() <= kVisibleLines) {
        scroll_offset_ = 0.0;
    }
}

void MessageLog::render(Framebuffer& fb,
                        const BitmapFont& fallback_font,
                        ITextRenderer* text_renderer) const noexcept {
    if (text_renderer == nullptr && !fallback_font.valid()) {
        return;
    }

    const Rect clip_rect{kPanelX, kPanelY, kPanelWidth, kPanelHeight};
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].text.empty()) {
            continue;
        }
        const auto dst_y =
            kPanelY + 4 +
            static_cast<std::int32_t>(static_cast<double>(i * kLinePitch) + scroll_offset_);
        const Color32 color = text_color_rgb(lines_[i].color);
        if (text_renderer != nullptr) {
            text_renderer->draw_outlined_text(fb, kPanelX, dst_y, lines_[i].text, color, clip_rect);
        } else {
            fallback_font.draw_text_tinted(
                fb, kPanelX, dst_y, lines_[i].text, color, false, clip_rect);
        }
    }
}

}  // namespace smashset
