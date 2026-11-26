#include "platform/text/text_renderer_factory.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>

namespace smashset::platform {

namespace {

constexpr std::size_t kMaxCachedGlyphRuns = 128;
constexpr COLORREF kOutlineColorRef = RGB(50, 50, 50);

// 8-neighborhood 1px outline offsets matching 0x0044c1c0 before drawing foreground at (1, 1).
constexpr std::array<std::pair<int, int>, 8> kOutlineOffsets{{
    {1, 0},
    {2, 0},
    {2, 1},
    {2, 2},
    {1, 2},
    {0, 2},
    {0, 1},
    {0, 0},
}};

[[nodiscard]] std::wstring multibyte_to_wide(UINT code_page, std::string_view input) {
    if (input.empty()) {
        return {};
    }
    const int needed =
        MultiByteToWideChar(code_page, 0, input.data(), static_cast<int>(input.size()), nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring out(static_cast<std::size_t>(needed), L'\0');
    MultiByteToWideChar(
        code_page, 0, input.data(), static_cast<int>(input.size()), out.data(), needed);
    return out;
}

[[nodiscard]] std::string wide_to_utf8(std::wstring_view wide) {
    if (wide.empty()) {
        return {};
    }
    const int needed = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(needed), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

class Win32GdiTextRenderer final : public ITextRenderer {
public:
    Win32GdiTextRenderer() {
        mem_dc_ = CreateCompatibleDC(nullptr);
        // Matches SmashSet.exe GDI font parameters at 0x0044c06d ("MS Gothic", 16x8, weight 100).
        font_ = CreateFontW(16,
                            8,
                            0,
                            0,
                            100,
                            FALSE,
                            FALSE,
                            FALSE,
                            SHIFTJIS_CHARSET,
                            OUT_DEFAULT_PRECIS,
                            CLIP_DEFAULT_PRECIS,
                            PROOF_QUALITY,
                            FIXED_PITCH,
                            L"\uFF2D\uFF33 \u30B4\u30B7\u30C3\u30AF");
    }

    ~Win32GdiTextRenderer() override {
        if (font_ != nullptr) {
            DeleteObject(font_);
            font_ = nullptr;
        }
        if (mem_dc_ != nullptr) {
            DeleteDC(mem_dc_);
            mem_dc_ = nullptr;
        }
    }

    void draw_outlined_text(Framebuffer& fb,
                            std::int32_t x,
                            std::int32_t y,
                            std::string_view utf8_text,
                            Color32 color,
                            std::optional<Rect> clip_rect) override {
        if (utf8_text.empty() || mem_dc_ == nullptr || font_ == nullptr) {
            return;
        }

        const CachedText* cached = find_or_rasterize(utf8_text, color);
        if (cached == nullptr || cached->width <= 0 || cached->height <= 0) {
            return;
        }

        std::int32_t min_x = 0;
        std::int32_t min_y = 0;
        std::int32_t max_x = fb.width();
        std::int32_t max_y = fb.height();
        if (clip_rect.has_value()) {
            min_x = std::max(min_x, clip_rect->x);
            min_y = std::max(min_y, clip_rect->y);
            max_x = std::min(max_x, clip_rect->x + clip_rect->w);
            max_y = std::min(max_y, clip_rect->y + clip_rect->h);
        }
        if (min_x >= max_x || min_y >= max_y) {
            return;
        }

        for (std::int32_t sy = 0; sy < cached->height; ++sy) {
            const std::int32_t dy = y + sy;
            if (dy < min_y || dy >= max_y) {
                continue;
            }
            const std::size_t row_off =
                static_cast<std::size_t>(sy) * static_cast<std::size_t>(cached->width);
            for (std::int32_t sx = 0; sx < cached->width; ++sx) {
                const std::int32_t dx = x + sx;
                if (dx < min_x || dx >= max_x) {
                    continue;
                }
                const Color32 px = cached->pixels[row_off + static_cast<std::size_t>(sx)];
                if (px.a != 0U) {
                    fb.set_pixel(dx, dy, px);
                }
            }
        }
    }

    [[nodiscard]] std::string_view name() const noexcept override {
        return "Win32GdiTextRenderer";
    }

private:
    struct CachedText {
        std::string text;
        Color32 color;
        std::int32_t width = 0;
        std::int32_t height = 0;
        std::vector<Color32> pixels;
    };

    [[nodiscard]] const CachedText* find_or_rasterize(std::string_view utf8_text,
                                                      Color32 color) {
        for (const auto& entry : cache_) {
            if (entry.color == color && entry.text == utf8_text) {
                return &entry;
            }
        }

        CachedText rasterized = rasterize(utf8_text, color);
        if (rasterized.width <= 0 || rasterized.height <= 0) {
            return nullptr;
        }

        if (cache_.size() >= kMaxCachedGlyphRuns) {
            cache_[evict_cursor_] = std::move(rasterized);
            const CachedText* ptr = &cache_[evict_cursor_];
            evict_cursor_ = (evict_cursor_ + 1U) % kMaxCachedGlyphRuns;
            return ptr;
        }

        cache_.push_back(std::move(rasterized));
        return &cache_.back();
    }

    [[nodiscard]] CachedText rasterize(std::string_view utf8_text, Color32 color) {
        CachedText out;
        out.text = std::string(utf8_text);
        out.color = color;

        const std::wstring wide = multibyte_to_wide(CP_UTF8, utf8_text);
        if (wide.empty()) {
            return out;
        }

        HGDIOBJ prev_font = SelectObject(mem_dc_, font_);
        SIZE extent{};
        const BOOL measured =
            GetTextExtentPoint32W(mem_dc_, wide.c_str(), static_cast<int>(wide.size()), &extent);
        if (!measured || extent.cx <= 0 || extent.cy <= 0) {
            SelectObject(mem_dc_, prev_font);
            return out;
        }

        const std::int32_t bmp_w = static_cast<std::int32_t>(extent.cx) + 2;
        const std::int32_t bmp_h = std::max<std::int32_t>(18, static_cast<std::int32_t>(extent.cy) + 2);

        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = bmp_w;
        bmi.bmiHeader.biHeight = -bmp_h;  // Top-down scanlines.
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        void* bits = nullptr;
        HBITMAP dib = CreateDIBSection(mem_dc_, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (dib == nullptr || bits == nullptr) {
            if (dib != nullptr) {
                DeleteObject(dib);
            }
            SelectObject(mem_dc_, prev_font);
            return out;
        }

        const std::size_t pixel_count =
            static_cast<std::size_t>(bmp_w) * static_cast<std::size_t>(bmp_h);
        std::memset(bits, 0, pixel_count * 4U);

        HGDIOBJ prev_bmp = SelectObject(mem_dc_, dib);
        SetMapMode(mem_dc_, MM_TEXT);
        SetBkMode(mem_dc_, TRANSPARENT);

        SetTextColor(mem_dc_, kOutlineColorRef);
        for (const auto [ox, oy] : kOutlineOffsets) {
            TextOutW(mem_dc_, ox, oy, wide.c_str(), static_cast<int>(wide.size()));
        }

        SetTextColor(mem_dc_, RGB(color.r, color.g, color.b));
        TextOutW(mem_dc_, 1, 1, wide.c_str(), static_cast<int>(wide.size()));
        GdiFlush();

        const auto* raw = static_cast<const std::uint8_t*>(bits);
        out.width = bmp_w;
        out.height = bmp_h;
        out.pixels.resize(pixel_count);
        for (std::size_t i = 0; i < pixel_count; ++i) {
            const std::uint8_t b = raw[i * 4U + 0U];
            const std::uint8_t g = raw[i * 4U + 1U];
            const std::uint8_t r = raw[i * 4U + 2U];
            if (r != 0U || g != 0U || b != 0U) {
                out.pixels[i] = Color32{r, g, b, 255};
            } else {
                out.pixels[i] = Color32{0, 0, 0, 0};
            }
        }

        SelectObject(mem_dc_, prev_bmp);
        SelectObject(mem_dc_, prev_font);
        DeleteObject(dib);
        return out;
    }

    HDC mem_dc_ = nullptr;
    HFONT font_ = nullptr;
    std::vector<CachedText> cache_;
    std::size_t evict_cursor_ = 0;
};

}  // namespace

std::unique_ptr<ITextRenderer> create_platform_text_renderer() {
    return std::make_unique<Win32GdiTextRenderer>();
}

std::string decode_shift_jis_to_utf8(std::string_view raw_cp932) {
    constexpr UINT kCodePageShiftJis = 932U;
    return wide_to_utf8(multibyte_to_wide(kCodePageShiftJis, raw_cp932));
}

}  // namespace smashset::platform
