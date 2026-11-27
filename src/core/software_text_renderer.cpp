#include "core/software_text_renderer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "core/binary_io.hpp"
#include "core/unifont_jp_data.hpp"
#include "core/zip_archive.hpp"

namespace smashset {

namespace {

constexpr std::size_t kMaxCachedGlyphRuns = 128;
constexpr std::int32_t kGlyphHeight = 16;
constexpr std::int32_t kSurfaceHeight = kGlyphHeight + 2;
constexpr Color32 kOutlineColor{50, 50, 50, 255};

constexpr std::array<std::pair<std::int32_t, std::int32_t>, 8> kOutlineOffsets{{
    {1, 0},
    {2, 0},
    {2, 1},
    {2, 2},
    {1, 2},
    {0, 2},
    {0, 1},
    {0, 0},
}};

struct GlyphEntry {
    std::uint16_t codepoint = 0;
    std::uint8_t width = 8;
    std::uint32_t bitmap_offset = 0;
};

struct GlyphAtlas {
    std::vector<GlyphEntry> entries;
    std::vector<std::uint8_t> bitmaps;
};

[[nodiscard]] GlyphAtlas build_glyph_atlas() {
    GlyphAtlas atlas;
    const auto inflated = inflate_raw_deflate(
        detail::unifont_jp_deflate_bytes(), detail::unifont_jp_uncompressed_size());
    if (!inflated.ok() || inflated.value().size() < 4U) {
        return atlas;
    }

    const std::span<const std::uint8_t> raw(inflated.value());
    const std::uint32_t count = detail::read_le_u32(raw, 0U);
    atlas.entries.reserve(count);
    atlas.bitmaps.reserve(raw.size());

    std::size_t pos = 4U;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (pos + 4U > raw.size()) {
            break;
        }
        const std::uint16_t cp = detail::read_le_u16(raw, pos);
        const std::uint8_t w = raw[pos + 2U];
        pos += 4U;
        if (w != 8U && w != 16U) {
            break;
        }
        const std::size_t bitmap_bytes = (w == 8U) ? 16U : 32U;
        if (pos + bitmap_bytes > raw.size()) {
            break;
        }
        const auto bmp_off = static_cast<std::uint32_t>(atlas.bitmaps.size());
        atlas.bitmaps.insert(atlas.bitmaps.end(),
                             raw.begin() + static_cast<std::ptrdiff_t>(pos),
                             raw.begin() + static_cast<std::ptrdiff_t>(pos + bitmap_bytes));
        atlas.entries.push_back(GlyphEntry{cp, w, bmp_off});
        pos += bitmap_bytes;
    }
    return atlas;
}

[[nodiscard]] const GlyphAtlas& glyph_atlas() {
    static const GlyphAtlas atlas = build_glyph_atlas();
    return atlas;
}

[[nodiscard]] const GlyphEntry* find_glyph_exact(const GlyphAtlas& atlas,
                                                 std::uint32_t codepoint) noexcept {
    if (codepoint > 0xFFFFU || atlas.entries.empty()) {
        return nullptr;
    }
    const auto cp16 = static_cast<std::uint16_t>(codepoint);
    const auto it = std::lower_bound(
        atlas.entries.begin(),
        atlas.entries.end(),
        cp16,
        [](const GlyphEntry& e, std::uint16_t target) { return e.codepoint < target; });
    if (it != atlas.entries.end() && it->codepoint == cp16) {
        return &(*it);
    }
    return nullptr;
}

[[nodiscard]] const GlyphEntry* find_glyph_with_fallback(const GlyphAtlas& atlas,
                                                         std::uint32_t codepoint) noexcept {
    if (const auto* exact = find_glyph_exact(atlas, codepoint)) {
        return exact;
    }
    if (const auto* repl = find_glyph_exact(atlas, 0xFFFDU)) {
        return repl;
    }
    return find_glyph_exact(atlas, static_cast<std::uint32_t>('?'));
}

[[nodiscard]] std::uint32_t decode_next_utf8(std::string_view text, std::size_t& pos) noexcept {
    constexpr std::uint32_t kReplacement = 0xFFFDU;
    if (pos >= text.size()) {
        return 0U;
    }

    const auto b0 = static_cast<std::uint8_t>(text[pos]);
    if (b0 < 0x80U) {
        ++pos;
        return b0;
    }
    if ((b0 & 0xE0U) == 0xC0U) {
        if (pos + 1U < text.size()) {
            const auto b1 = static_cast<std::uint8_t>(text[pos + 1U]);
            if ((b1 & 0xC0U) == 0x80U) {
                const std::uint32_t cp =
                    ((static_cast<std::uint32_t>(b0 & 0x1FU) << 6U) | (b1 & 0x3FU));
                if (cp >= 0x80U) {
                    pos += 2U;
                    return cp;
                }
            }
        }
        ++pos;
        return kReplacement;
    }
    if ((b0 & 0xF0U) == 0xE0U) {
        if (pos + 2U < text.size()) {
            const auto b1 = static_cast<std::uint8_t>(text[pos + 1U]);
            const auto b2 = static_cast<std::uint8_t>(text[pos + 2U]);
            if ((b1 & 0xC0U) == 0x80U && (b2 & 0xC0U) == 0x80U) {
                const std::uint32_t cp =
                    ((static_cast<std::uint32_t>(b0 & 0x0FU) << 12U) |
                     (static_cast<std::uint32_t>(b1 & 0x3FU) << 6U) |
                     (b2 & 0x3FU));
                if (cp >= 0x800U && (cp < 0xD800U || cp > 0xDFFFU)) {
                    pos += 3U;
                    return cp;
                }
            }
        }
        ++pos;
        return kReplacement;
    }
    if ((b0 & 0xF8U) == 0xF0U) {
        if (pos + 3U < text.size()) {
            const auto b1 = static_cast<std::uint8_t>(text[pos + 1U]);
            const auto b2 = static_cast<std::uint8_t>(text[pos + 2U]);
            const auto b3 = static_cast<std::uint8_t>(text[pos + 3U]);
            if ((b1 & 0xC0U) == 0x80U && (b2 & 0xC0U) == 0x80U && (b3 & 0xC0U) == 0x80U) {
                const std::uint32_t cp =
                    ((static_cast<std::uint32_t>(b0 & 0x07U) << 18U) |
                     (static_cast<std::uint32_t>(b1 & 0x3FU) << 12U) |
                     (static_cast<std::uint32_t>(b2 & 0x3FU) << 6U) |
                     (b3 & 0x3FU));
                if (cp >= 0x10000U && cp <= 0x10FFFFU) {
                    pos += 4U;
                    return cp;
                }
            }
        }
        ++pos;
        return kReplacement;
    }

    ++pos;
    return kReplacement;
}

[[nodiscard]] bool glyph_pixel_on(const GlyphAtlas& atlas,
                                  const GlyphEntry& glyph,
                                  std::int32_t gx,
                                  std::int32_t gy) noexcept {
    const std::size_t row_bytes = (glyph.width == 16U) ? 2U : 1U;
    const std::size_t byte_off =
        glyph.bitmap_offset + static_cast<std::size_t>(gy) * row_bytes +
        static_cast<std::size_t>(gx / 8);
    const std::uint8_t bit_shift = static_cast<std::uint8_t>(7 - (gx % 8));
    return ((atlas.bitmaps[byte_off] >> bit_shift) & 0x01U) != 0U;
}

}  // namespace

std::size_t SoftwareTextRenderer::glyph_count() const noexcept {
    return glyph_atlas().entries.size();
}

bool SoftwareTextRenderer::has_glyph(std::uint32_t codepoint) const noexcept {
    return find_glyph_exact(glyph_atlas(), codepoint) != nullptr;
}

void SoftwareTextRenderer::draw_outlined_text(Framebuffer& fb,
                                              std::int32_t x,
                                              std::int32_t y,
                                              std::string_view utf8_text,
                                              Color32 color,
                                              std::optional<Rect> clip_rect) {
    if (utf8_text.empty()) {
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

const SoftwareTextRenderer::CachedText* SoftwareTextRenderer::find_or_rasterize(
    std::string_view utf8_text,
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

SoftwareTextRenderer::CachedText SoftwareTextRenderer::rasterize(std::string_view utf8_text,
                                                                 Color32 color) {
    CachedText out;
    out.text = std::string(utf8_text);
    out.color = color;

    const GlyphAtlas& atlas = glyph_atlas();
    std::vector<const GlyphEntry*> glyphs;
    glyphs.reserve(utf8_text.size());

    std::int32_t total_advance = 0;
    std::size_t pos = 0;
    while (pos < utf8_text.size()) {
        const std::uint32_t cp = decode_next_utf8(utf8_text, pos);
        const GlyphEntry* glyph = find_glyph_with_fallback(atlas, cp);
        if (glyph != nullptr) {
            glyphs.push_back(glyph);
            total_advance += static_cast<std::int32_t>(glyph->width);
        }
    }

    if (glyphs.empty() || total_advance <= 0) {
        return out;
    }

    out.width = total_advance + 2;
    out.height = kSurfaceHeight;
    out.pixels.assign(
        static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height),
        Color32{0, 0, 0, 0});

    // Pass 1: 8-neighborhood 1px outline around (pen_x + gx + 1, gy + 1), matching Win32GDI.
    std::int32_t pen_x = 0;
    for (const GlyphEntry* glyph : glyphs) {
        const auto gw = static_cast<std::int32_t>(glyph->width);
        for (std::int32_t gy = 0; gy < kGlyphHeight; ++gy) {
            for (std::int32_t gx = 0; gx < gw; ++gx) {
                if (!glyph_pixel_on(atlas, *glyph, gx, gy)) {
                    continue;
                }
                for (const auto [ox, oy] : kOutlineOffsets) {
                    const std::int32_t px = pen_x + gx + ox;
                    const std::int32_t py = gy + oy;
                    out.pixels[static_cast<std::size_t>(py) * static_cast<std::size_t>(out.width) +
                               static_cast<std::size_t>(px)] = kOutlineColor;
                }
            }
        }
        pen_x += gw;
    }

    // Pass 2: crisp foreground glyph bits centered inside the 1px border at (pen_x + gx + 1, gy + 1).
    pen_x = 0;
    for (const GlyphEntry* glyph : glyphs) {
        const auto gw = static_cast<std::int32_t>(glyph->width);
        for (std::int32_t gy = 0; gy < kGlyphHeight; ++gy) {
            for (std::int32_t gx = 0; gx < gw; ++gx) {
                if (!glyph_pixel_on(atlas, *glyph, gx, gy)) {
                    continue;
                }
                const std::int32_t px = pen_x + gx + 1;
                const std::int32_t py = gy + 1;
                out.pixels[static_cast<std::size_t>(py) * static_cast<std::size_t>(out.width) +
                           static_cast<std::size_t>(px)] = Color32{color.r, color.g, color.b, 255U};
            }
        }
        pen_x += gw;
    }

    return out;
}

}  // namespace smashset
