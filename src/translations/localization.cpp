#include "translations/localization.hpp"

#include <algorithm>
#include <cstdio>
#include <optional>
#include <vector>

#include "core/binary_io.hpp"
#include "translations/original_text_map.hpp"
#include "translations/translations_en.hpp"

namespace smashset {

namespace {

struct PeSection {
    std::uint64_t virtual_start = 0;
    std::uint64_t virtual_span = 0;
    std::uint32_t raw_offset = 0;
    std::uint32_t raw_size = 0;
};

struct PeLayout {
    std::vector<PeSection> sections;
};

[[nodiscard]] std::optional<PeLayout> parse_pe32_sections(std::span<const std::uint8_t> bytes) {
    if (bytes.size() < 0x40U || bytes[0] != 'M' || bytes[1] != 'Z') {
        return std::nullopt;
    }

    const std::uint32_t pe_offset = detail::read_le_u32(bytes, 0x3CU);
    if (pe_offset > bytes.size() || bytes.size() - pe_offset < 24U) {
        return std::nullopt;
    }
    if (bytes[pe_offset] != 'P' || bytes[pe_offset + 1U] != 'E' || bytes[pe_offset + 2U] != 0 ||
        bytes[pe_offset + 3U] != 0) {
        return std::nullopt;
    }

    const std::uint16_t num_sections = detail::read_le_u16(bytes, pe_offset + 6U);
    const std::uint16_t opt_header_size = detail::read_le_u16(bytes, pe_offset + 20U);
    const std::size_t opt_offset = static_cast<std::size_t>(pe_offset) + 24U;
    if (opt_header_size < 32U || opt_offset + opt_header_size > bytes.size()) {
        return std::nullopt;
    }

    const std::uint16_t opt_magic = detail::read_le_u16(bytes, opt_offset);
    if (opt_magic != 0x010BU) {
        return std::nullopt;  // Require PE32 (32-bit x86).
    }

    const std::uint32_t image_base = detail::read_le_u32(bytes, opt_offset + 28U);
    const std::size_t sec_table_offset = opt_offset + opt_header_size;
    const std::size_t needed_bytes = static_cast<std::size_t>(num_sections) * 40U;
    if (sec_table_offset > bytes.size() || bytes.size() - sec_table_offset < needed_bytes) {
        return std::nullopt;
    }

    PeLayout layout;
    layout.sections.reserve(num_sections);
    for (std::uint16_t i = 0; i < num_sections; ++i) {
        const std::size_t entry = sec_table_offset + static_cast<std::size_t>(i) * 40U;
        const std::uint32_t v_size = detail::read_le_u32(bytes, entry + 8U);
        const std::uint32_t v_addr = detail::read_le_u32(bytes, entry + 12U);
        const std::uint32_t raw_size = detail::read_le_u32(bytes, entry + 16U);
        const std::uint32_t raw_ptr = detail::read_le_u32(bytes, entry + 20U);

        const std::uint64_t span = std::max(v_size, raw_size);
        layout.sections.push_back(PeSection{
            static_cast<std::uint64_t>(image_base) + v_addr,
            span,
            raw_ptr,
            raw_size,
        });
    }
    return layout;
}

[[nodiscard]] std::optional<std::string_view> read_cstr_at_va(std::span<const std::uint8_t> bytes,
                                                              const PeLayout& layout,
                                                              std::uint32_t va) noexcept {
    constexpr std::size_t kMaxStringLen = 256U;
    const auto va64 = static_cast<std::uint64_t>(va);
    for (const auto& sec : layout.sections) {
        if (va64 < sec.virtual_start || va64 >= sec.virtual_start + sec.virtual_span) {
            continue;
        }
        const std::uint64_t rel = va64 - sec.virtual_start;
        if (rel >= sec.raw_size) {
            return std::nullopt;
        }
        const std::uint64_t file_off = static_cast<std::uint64_t>(sec.raw_offset) + rel;
        if (file_off >= bytes.size()) {
            return std::nullopt;
        }
        const auto start = static_cast<std::size_t>(file_off);
        const std::size_t max_end = std::min(bytes.size(), start + kMaxStringLen);
        for (std::size_t pos = start; pos < max_end; ++pos) {
            if (bytes[pos] == 0U) {
                return std::string_view(reinterpret_cast<const char*>(bytes.data() + start),
                                        pos - start);
            }
        }
        return std::nullopt;
    }
    return std::nullopt;
}

}  // namespace

void Localization::reset() noexcept {
    language_ = Language::English;
    for (auto& entry : ja_overrides_) {
        entry.clear();
    }
}

Language Localization::toggle_language() noexcept {
    language_ = (language_ == Language::English) ? Language::Japanese : Language::English;
    return language_;
}

std::size_t Localization::load_original_japanese_from_bytes(std::span<const std::uint8_t> pe_bytes,
                                                            const ShiftJisDecoder& decoder) {
    for (auto& entry : ja_overrides_) {
        entry.clear();
    }

    const auto layout = parse_pe32_sections(pe_bytes);
    if (!layout.has_value()) {
        return 0;
    }

    std::size_t loaded = 0;
    for (const auto& ref : kOriginalJaStringRefs) {
        const auto raw = read_cstr_at_va(pe_bytes, *layout, ref.virtual_address);
        if (!raw.has_value() || raw->empty()) {
            continue;
        }
        const auto idx = static_cast<std::size_t>(ref.key);
        if (idx >= ja_overrides_.size()) {
            continue;
        }
        ja_overrides_[idx] = decoder ? decoder(*raw) : std::string(*raw);
        if (!ja_overrides_[idx].empty()) {
            ++loaded;
        }
    }
    return loaded;
}

std::size_t Localization::load_original_japanese_from_file(const std::filesystem::path& exe_path,
                                                           const ShiftJisDecoder& decoder) {
    auto bytes = detail::read_binary_file(exe_path, "SmashSet executable");
    if (!bytes.ok()) {
        return 0;
    }
    return load_original_japanese_from_bytes(bytes.value(), decoder);
}

std::size_t Localization::original_japanese_count() const noexcept {
    std::size_t count = 0;
    for (const auto& entry : ja_overrides_) {
        if (!entry.empty()) {
            ++count;
        }
    }
    return count;
}

std::string_view Localization::get(TextKey key) const noexcept {
    return get(language_, key);
}

std::string_view Localization::get(Language lang, TextKey key) const noexcept {
    const auto idx = static_cast<std::size_t>(key);
    if (idx >= static_cast<std::size_t>(TextKey::kCount)) {
        return {};
    }
    if (lang == Language::Japanese && !ja_overrides_[idx].empty()) {
        return ja_overrides_[idx];
    }
    return kEnglishTranslations[idx].utf8_text;
}

std::string Localization::format_stat(TextKey key, std::int32_t value) const {
    const std::string_view tmpl = get(key);
    if (const std::size_t pos8 = tmpl.find("%8d"); pos8 != std::string_view::npos) {
        char num[32]{};
        std::snprintf(num, sizeof(num), "%8d", value);
        std::string out(tmpl);
        out.replace(pos8, 3U, num);
        return out;
    }
    if (const std::size_t pos = tmpl.find("%d"); pos != std::string_view::npos) {
        char num[32]{};
        std::snprintf(num, sizeof(num), "%d", value);
        std::string out(tmpl);
        out.replace(pos, 2U, num);
        return out;
    }
    return std::string(tmpl);
}

}  // namespace smashset
