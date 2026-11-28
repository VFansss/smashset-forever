#include "core/pe_icon.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "core/binary_io.hpp"

namespace smashset {

namespace {

constexpr std::uint32_t kResourceTypeIcon = 3U;
constexpr std::uint32_t kResourceTypeGroupIcon = 14U;
constexpr std::uint32_t kResourceSubdirFlag = 0x80000000U;

struct PeSection {
    std::uint32_t rva = 0;
    std::uint32_t span = 0;
    std::uint32_t raw_ptr = 0;
    std::uint32_t raw_size = 0;
};

struct ResourceLeaf {
    std::uint32_t type_id = 0;
    std::uint32_t res_id = 0;
    std::uint32_t lang_id = 0;
    std::uint32_t data_rva = 0;
    std::uint32_t size = 0;
};

struct ParsedPeResources {
    std::vector<PeSection> sections;
    std::uint32_t rsrc_offset = 0;
    std::uint32_t rsrc_limit = 0;
};

[[nodiscard]] std::span<const std::uint8_t> rva_span(std::span<const std::uint8_t> pe_bytes,
                                                     const std::vector<PeSection>& sections,
                                                     std::uint32_t rva,
                                                     std::uint32_t size) noexcept {
    if (size == 0U) {
        return {};
    }
    for (const auto& sec : sections) {
        if (rva < sec.rva) {
            continue;
        }
        const std::uint32_t rel = rva - sec.rva;
        if (rel >= sec.raw_size || size > sec.raw_size - rel) {
            continue;
        }
        const std::size_t off = static_cast<std::size_t>(sec.raw_ptr) + rel;
        if (off <= pe_bytes.size() && size <= pe_bytes.size() - off) {
            return pe_bytes.subspan(off, size);
        }
    }
    return {};
}

void collect_dir_leaves(std::span<const std::uint8_t> rsrc_bytes,
                        std::uint32_t rel_off,
                        int depth,
                        std::uint32_t type_id,
                        std::uint32_t res_id,
                        std::vector<ResourceLeaf>& out) {
    if (depth > 3 || rel_off > rsrc_bytes.size() || rsrc_bytes.size() - rel_off < 16U) {
        return;
    }
    const std::uint16_t n_named = detail::read_le_u16(rsrc_bytes, rel_off + 12U);
    const std::uint16_t n_id = detail::read_le_u16(rsrc_bytes, rel_off + 14U);
    const std::size_t total = static_cast<std::size_t>(n_named) + n_id;
    const std::size_t table_off = static_cast<std::size_t>(rel_off) + 16U;
    if (total > 4096U || table_off + total * 8U > rsrc_bytes.size()) {
        return;
    }

    for (std::size_t i = 0; i < total; ++i) {
        const std::size_t e_off = table_off + i * 8U;
        const std::uint32_t name_or_id = detail::read_le_u32(rsrc_bytes, e_off);
        const std::uint32_t offset_to_data = detail::read_le_u32(rsrc_bytes, e_off + 4U);
        const std::uint32_t child_off = offset_to_data & ~kResourceSubdirFlag;
        const bool is_subdir = (offset_to_data & kResourceSubdirFlag) != 0U;

        const std::uint32_t cur_type = (depth == 0) ? name_or_id : type_id;
        const std::uint32_t cur_res = (depth == 1) ? name_or_id : res_id;

        if (depth == 0 && (cur_type & kResourceSubdirFlag) == 0U &&
            cur_type != kResourceTypeIcon && cur_type != kResourceTypeGroupIcon) {
            continue;
        }

        if (is_subdir) {
            if (depth < 2) {
                collect_dir_leaves(rsrc_bytes, child_off, depth + 1, cur_type, cur_res, out);
            }
        } else if (depth == 2) {
            if (child_off + 16U <= rsrc_bytes.size()) {
                out.push_back(ResourceLeaf{
                    cur_type,
                    cur_res,
                    name_or_id,
                    detail::read_le_u32(rsrc_bytes, child_off),
                    detail::read_le_u32(rsrc_bytes, child_off + 4U),
                });
            }
        }
    }
}

[[nodiscard]] Result<ParsedPeResources> parse_pe_resources(std::span<const std::uint8_t> pe_bytes) {
    if (pe_bytes.size() < 0x40U || pe_bytes[0] != 'M' || pe_bytes[1] != 'Z') {
        return Result<ParsedPeResources>::failure("Not a valid MZ/PE executable.");
    }
    const std::uint32_t pe_off = detail::read_le_u32(pe_bytes, 0x3CU);
    if (pe_off > pe_bytes.size() || pe_bytes.size() - pe_off < 24U) {
        return Result<ParsedPeResources>::failure("Truncated PE header.");
    }
    if (pe_bytes[pe_off] != 'P' || pe_bytes[pe_off + 1U] != 'E' || pe_bytes[pe_off + 2U] != 0 ||
        pe_bytes[pe_off + 3U] != 0) {
        return Result<ParsedPeResources>::failure("Invalid PE signature.");
    }

    const std::uint16_t num_sections = detail::read_le_u16(pe_bytes, pe_off + 6U);
    const std::uint16_t opt_size = detail::read_le_u16(pe_bytes, pe_off + 20U);
    const std::size_t opt_off = static_cast<std::size_t>(pe_off) + 24U;
    if (opt_size < 120U || opt_off + opt_size > pe_bytes.size()) {
        return Result<ParsedPeResources>::failure("Unsupported or truncated PE32 optional header.");
    }
    if (detail::read_le_u16(pe_bytes, opt_off) != 0x010BU) {
        return Result<ParsedPeResources>::failure("Expected PE32 32-bit executable.");
    }

    const std::uint32_t num_rva = detail::read_le_u32(pe_bytes, opt_off + 92U);
    if (num_rva <= 2U) {
        return Result<ParsedPeResources>::failure("PE executable has no resource directory.");
    }
    const std::uint32_t rsrc_rva = detail::read_le_u32(pe_bytes, opt_off + 96U + 16U);
    const std::uint32_t rsrc_size = detail::read_le_u32(pe_bytes, opt_off + 96U + 20U);
    if (rsrc_rva == 0U || rsrc_size == 0U) {
        return Result<ParsedPeResources>::failure("PE resource directory is empty.");
    }

    const std::size_t sec_table_off = opt_off + opt_size;
    if (sec_table_off + static_cast<std::size_t>(num_sections) * 40U > pe_bytes.size()) {
        return Result<ParsedPeResources>::failure("PE section table truncated.");
    }

    ParsedPeResources parsed;
    parsed.sections.reserve(num_sections);
    for (std::uint16_t i = 0; i < num_sections; ++i) {
        const std::size_t e = sec_table_off + static_cast<std::size_t>(i) * 40U;
        const std::uint32_t v_size = detail::read_le_u32(pe_bytes, e + 8U);
        const std::uint32_t v_addr = detail::read_le_u32(pe_bytes, e + 12U);
        const std::uint32_t raw_size = detail::read_le_u32(pe_bytes, e + 16U);
        const std::uint32_t raw_ptr = detail::read_le_u32(pe_bytes, e + 20U);
        parsed.sections.push_back(PeSection{v_addr, std::max(v_size, raw_size), raw_ptr, raw_size});
    }

    for (const auto& sec : parsed.sections) {
        if (rsrc_rva >= sec.rva && rsrc_rva - sec.rva < sec.raw_size) {
            const std::uint32_t rel = rsrc_rva - sec.rva;
            parsed.rsrc_offset = sec.raw_ptr + rel;
            const std::uint32_t avail_sec = sec.raw_size - rel;
            const std::uint32_t avail_file =
                parsed.rsrc_offset <= pe_bytes.size()
                    ? static_cast<std::uint32_t>(pe_bytes.size() - parsed.rsrc_offset)
                    : 0U;
            parsed.rsrc_limit = std::min(avail_sec, avail_file);
            return Result<ParsedPeResources>::success(std::move(parsed));
        }
    }
    return Result<ParsedPeResources>::failure("Failed to map PE resource RVA to file offset.");
}

[[nodiscard]] Result<DecodedIcon> decode_icon_dib(std::span<const std::uint8_t> dib,
                                                  std::int32_t expected_height_hint) {
    if (dib.size() < 40U) {
        return Result<DecodedIcon>::failure("Icon resource DIB too small.");
    }
    const std::uint32_t header_size = detail::read_le_u32(dib, 0U);
    if (header_size < 40U || header_size > dib.size()) {
        return Result<DecodedIcon>::failure("Unsupported icon DIB header size.");
    }
    const std::int32_t w = detail::read_le_i32(dib, 4U);
    const std::int32_t raw_h = detail::read_le_i32(dib, 8U);
    const std::uint16_t planes = detail::read_le_u16(dib, 12U);
    const std::uint16_t bpp = detail::read_le_u16(dib, 14U);
    const std::uint32_t compression = detail::read_le_u32(dib, 16U);
    const std::uint32_t colors_used = detail::read_le_u32(dib, 32U);

    if (w <= 0 || w > 512 || raw_h == 0 || raw_h == std::numeric_limits<std::int32_t>::min()) {
        return Result<DecodedIcon>::failure("Invalid icon dimensions.");
    }
    if (planes != 1U || compression != 0U ||
        (bpp != 1U && bpp != 4U && bpp != 8U && bpp != 24U && bpp != 32U)) {
        return Result<DecodedIcon>::failure("Unsupported icon pixel format.");
    }

    const bool top_down = raw_h < 0;
    const std::int32_t abs_h = top_down ? -raw_h : raw_h;
    bool has_and_mask = true;
    std::int32_t h = abs_h / 2;
    if (expected_height_hint > 0 && abs_h == expected_height_hint) {
        h = abs_h;
        has_and_mask = false;
    }
    if (h <= 0 || h > 512) {
        return Result<DecodedIcon>::failure("Invalid decoded icon height.");
    }

    std::size_t cursor = header_size;
    std::vector<Color32> palette;
    if (bpp <= 8U) {
        const std::uint32_t max_pal = 1U << bpp;
        const std::uint32_t count = (colors_used != 0U) ? colors_used : max_pal;
        const std::size_t pal_bytes = static_cast<std::size_t>(count) * 4U;
        if (count > 256U || cursor + pal_bytes > dib.size()) {
            return Result<DecodedIcon>::failure("Truncated icon palette.");
        }
        palette.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::size_t p = cursor + static_cast<std::size_t>(i) * 4U;
            palette.push_back(Color32{dib[p + 2U], dib[p + 1U], dib[p + 0U], 255U});
        }
        cursor += pal_bytes;
    }

    const std::size_t xor_stride =
        ((static_cast<std::size_t>(w) * bpp + 31U) / 32U) * 4U;
    const std::size_t xor_bytes = xor_stride * static_cast<std::size_t>(h);
    if (cursor + xor_bytes > dib.size()) {
        return Result<DecodedIcon>::failure("Truncated icon XOR pixel payload.");
    }
    const std::span<const std::uint8_t> xor_data = dib.subspan(cursor, xor_bytes);
    cursor += xor_bytes;

    const std::size_t and_stride = ((static_cast<std::size_t>(w) + 31U) / 32U) * 4U;
    const std::size_t and_bytes = and_stride * static_cast<std::size_t>(h);
    std::span<const std::uint8_t> and_data;
    if (has_and_mask && cursor + and_bytes <= dib.size()) {
        and_data = dib.subspan(cursor, and_bytes);
    }

    DecodedIcon icon;
    icon.width = w;
    icon.height = h;
    icon.pixels.resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));

    bool has_alpha_channel = false;
    if (bpp == 32U) {
        for (std::size_t y = 0; y < static_cast<std::size_t>(h) && !has_alpha_channel; ++y) {
            for (std::size_t x = 0; x < static_cast<std::size_t>(w); ++x) {
                if (xor_data[y * xor_stride + x * 4U + 3U] != 0U) {
                    has_alpha_channel = true;
                    break;
                }
            }
        }
    }

    for (std::int32_t file_row = 0; file_row < h; ++file_row) {
        const std::int32_t dst_y = top_down ? file_row : (h - 1 - file_row);
        const std::size_t src_row_off = static_cast<std::size_t>(file_row) * xor_stride;
        const std::size_t dst_row_off = static_cast<std::size_t>(dst_y) * static_cast<std::size_t>(w);

        for (std::int32_t x = 0; x < w; ++x) {
            const auto ux = static_cast<std::size_t>(x);
            Color32 px{};
            if (bpp == 32U) {
                const std::size_t p = src_row_off + ux * 4U;
                px = Color32{
                    xor_data[p + 2U],
                    xor_data[p + 1U],
                    xor_data[p + 0U],
                    has_alpha_channel ? xor_data[p + 3U] : std::uint8_t{255},
                };
            } else if (bpp == 24U) {
                const std::size_t p = src_row_off + ux * 3U;
                px = Color32{xor_data[p + 2U], xor_data[p + 1U], xor_data[p + 0U], 255U};
            } else {
                std::uint8_t index = 0U;
                if (bpp == 1U) {
                    index = static_cast<std::uint8_t>(
                        (xor_data[src_row_off + ux / 8U] >> (7U - (ux % 8U))) & 0x01U);
                } else if (bpp == 4U) {
                    const std::uint8_t b = xor_data[src_row_off + ux / 2U];
                    index = static_cast<std::uint8_t>((ux % 2U == 0U) ? (b >> 4U) : (b & 0x0FU));
                } else {
                    index = xor_data[src_row_off + ux];
                }
                if (index < palette.size()) {
                    px = palette[index];
                }
            }

            if (!and_data.empty() && !(bpp == 32U && has_alpha_channel)) {
                const std::size_t mask_off =
                    static_cast<std::size_t>(file_row) * and_stride + ux / 8U;
                const bool transparent =
                    ((and_data[mask_off] >> (7U - (ux % 8U))) & 0x01U) != 0U;
                if (transparent) {
                    px.a = 0U;
                }
            }
            icon.pixels[dst_row_off + ux] = px;
        }
    }

    return Result<DecodedIcon>::success(std::move(icon));
}

}  // namespace

Result<DecodedIcon> extract_pe_icon_from_bytes(std::span<const std::uint8_t> pe_bytes) {
    auto parsed = parse_pe_resources(pe_bytes);
    if (!parsed.ok()) {
        return Result<DecodedIcon>::failure(parsed.error());
    }

    const std::span<const std::uint8_t> rsrc_bytes =
        pe_bytes.subspan(parsed.value().rsrc_offset, parsed.value().rsrc_limit);
    std::vector<ResourceLeaf> leaves;
    collect_dir_leaves(rsrc_bytes, 0U, 0, 0U, 0U, leaves);

    const auto find_icon_leaf = [&](std::uint16_t icon_id,
                                    std::uint32_t pref_lang) -> const ResourceLeaf* {
        const ResourceLeaf* fallback = nullptr;
        for (const auto& leaf : leaves) {
            if (leaf.type_id == kResourceTypeIcon && leaf.res_id == icon_id) {
                if (leaf.lang_id == pref_lang) {
                    return &leaf;
                }
                if (fallback == nullptr) {
                    fallback = &leaf;
                }
            }
        }
        return fallback;
    };

    struct Candidate {
        const ResourceLeaf* icon_leaf = nullptr;
        std::int32_t width = 0;
        std::int32_t height = 0;
        std::uint16_t bpp = 0;
    };
    Candidate best;

    for (const auto& leaf : leaves) {
        if (leaf.type_id != kResourceTypeGroupIcon) {
            continue;
        }
        const auto grp =
            rva_span(pe_bytes, parsed.value().sections, leaf.data_rva, leaf.size);
        if (grp.size() < 6U || detail::read_le_u16(grp, 0U) != 0U ||
            detail::read_le_u16(grp, 2U) != 1U) {
            continue;
        }
        const std::uint16_t count = detail::read_le_u16(grp, 4U);
        if (6U + static_cast<std::size_t>(count) * 14U > grp.size()) {
            continue;
        }

        for (std::uint16_t i = 0; i < count; ++i) {
            const std::size_t off = 6U + static_cast<std::size_t>(i) * 14U;
            const std::int32_t w = (grp[off] == 0U) ? 256 : static_cast<std::int32_t>(grp[off]);
            const std::int32_t h =
                (grp[off + 1U] == 0U) ? 256 : static_cast<std::int32_t>(grp[off + 1U]);
            const std::uint16_t bpp = detail::read_le_u16(grp, off + 6U);
            const std::uint16_t icon_id = detail::read_le_u16(grp, off + 12U);
            const ResourceLeaf* icon_leaf = find_icon_leaf(icon_id, leaf.lang_id);
            if (icon_leaf == nullptr) {
                continue;
            }
            const std::int64_t area = static_cast<std::int64_t>(w) * h;
            const std::int64_t best_area = static_cast<std::int64_t>(best.width) * best.height;
            if (best.icon_leaf == nullptr || area > best_area ||
                (area == best_area && bpp > best.bpp)) {
                best = Candidate{icon_leaf, w, h, bpp};
            }
        }
    }

    if (best.icon_leaf != nullptr) {
        const auto dib = rva_span(
            pe_bytes, parsed.value().sections, best.icon_leaf->data_rva, best.icon_leaf->size);
        return decode_icon_dib(dib, best.height);
    }

    for (const auto& leaf : leaves) {
        if (leaf.type_id == kResourceTypeIcon) {
            const auto dib = rva_span(pe_bytes, parsed.value().sections, leaf.data_rva, leaf.size);
            if (auto res = decode_icon_dib(dib, 0); res.ok()) {
                return res;
            }
        }
    }
    return Result<DecodedIcon>::failure("No supported icon resource found in PE32 executable.");
}

Result<DecodedIcon> extract_pe_icon_from_file(const std::filesystem::path& exe_path) {
    auto bytes = detail::read_binary_file(exe_path, "PE executable");
    if (!bytes.ok()) {
        return Result<DecodedIcon>::failure(bytes.error());
    }
    return extract_pe_icon_from_bytes(bytes.value());
}

}  // namespace smashset
