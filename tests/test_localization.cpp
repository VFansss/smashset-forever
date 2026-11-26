#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "test_harness.hpp"
#include "translations/localization.hpp"
#include "translations/original_text_map.hpp"
#include "translations/text_keys.hpp"
#include "translations/translations_en.hpp"

namespace {

void write_u16(std::vector<std::uint8_t>& buf, std::size_t off, std::uint16_t val) {
    buf[off] = static_cast<std::uint8_t>(val & 0xFFU);
    buf[off + 1U] = static_cast<std::uint8_t>((val >> 8U) & 0xFFU);
}

void write_u32(std::vector<std::uint8_t>& buf, std::size_t off, std::uint32_t val) {
    buf[off] = static_cast<std::uint8_t>(val & 0xFFU);
    buf[off + 1U] = static_cast<std::uint8_t>((val >> 8U) & 0xFFU);
    buf[off + 2U] = static_cast<std::uint8_t>((val >> 16U) & 0xFFU);
    buf[off + 3U] = static_cast<std::uint8_t>((val >> 24U) & 0xFFU);
}

[[nodiscard]] std::vector<std::uint8_t> build_synthetic_pe32(std::uint32_t image_base,
                                                             std::uint32_t sec_rva,
                                                             std::uint32_t sec_size) {
    constexpr std::uint32_t kPeOffset = 0x80U;
    constexpr std::uint16_t kOptSize = 224U;
    constexpr std::uint32_t kRawOffset = 0x200U;

    std::vector<std::uint8_t> pe(kRawOffset + sec_size, 0U);
    pe[0] = 'M';
    pe[1] = 'Z';
    write_u32(pe, 0x3CU, kPeOffset);

    pe[kPeOffset + 0U] = 'P';
    pe[kPeOffset + 1U] = 'E';
    write_u16(pe, kPeOffset + 4U, 0x014CU);  // x86
    write_u16(pe, kPeOffset + 6U, 1U);       // 1 section
    write_u16(pe, kPeOffset + 20U, kOptSize);

    const std::size_t opt_off = kPeOffset + 24U;
    write_u16(pe, opt_off, 0x010BU);             // PE32 magic
    write_u32(pe, opt_off + 28U, image_base);    // ImageBase

    const std::size_t sec_off = opt_off + kOptSize;
    std::memcpy(pe.data() + sec_off, ".data", 5U);
    write_u32(pe, sec_off + 8U, sec_size);       // VirtualSize
    write_u32(pe, sec_off + 12U, sec_rva);       // VirtualAddress
    write_u32(pe, sec_off + 16U, sec_size);      // SizeOfRawData
    write_u32(pe, sec_off + 20U, kRawOffset);    // PointerToRawData
    return pe;
}

void write_pe_cstr(std::vector<std::uint8_t>& pe,
                   std::uint32_t image_base,
                   std::uint32_t sec_rva,
                   std::uint32_t va,
                   std::string_view text) {
    const std::size_t off = 0x200U + (va - (image_base + sec_rva));
    std::memcpy(pe.data() + off, text.data(), text.size());
    pe[off + text.size()] = 0U;
}

}  // namespace

TEST_CASE("Localization defaults to English and keeps TextKey alignment exact") {
    smashset::Localization loc;
    CHECK(loc.language() == smashset::Language::English);
    CHECK(loc.original_japanese_count() == 0U);

    for (std::uint16_t i = 0; i < static_cast<std::uint16_t>(smashset::TextKey::kCount); ++i) {
        const auto key = static_cast<smashset::TextKey>(i);
        CHECK(smashset::kEnglishTranslations[i].key == key);
        CHECK(!loc.get(smashset::Language::English, key).empty());
        CHECK(!loc.get(key).empty());
    }

    std::set<smashset::TextKey> seen_keys;
    for (const auto& ref : smashset::kOriginalJaStringRefs) {
        CHECK(static_cast<std::size_t>(ref.key) <
              static_cast<std::size_t>(smashset::TextKey::kCount));
        CHECK(seen_keys.insert(ref.key).second);
    }
}

TEST_CASE("Localization format_stat safely renders integer placeholders") {
    smashset::Localization loc;
    CHECK(loc.format_stat(smashset::TextKey::StatMaxStage, 12) == "  MAX STAGE [      12]");
    CHECK(loc.format_stat(smashset::TextKey::StatMaxScore, 0) == "  MAX SCORE [       0]");
}

TEST_CASE("Localization extracts VA strings from PE32 bytes and falls back to EN when missing") {
    std::vector<std::uint8_t> pe = build_synthetic_pe32(0x00400000U, 0x0008B000U, 0x6000U);
    write_pe_cstr(pe, 0x00400000U, 0x0008B000U, 0x0048B88CU, "SYNTH_TITLE");
    write_pe_cstr(pe, 0x00400000U, 0x0008B000U, 0x0048FD40U, "SYNTH_PLAY_DESC");
    write_pe_cstr(pe, 0x00400000U, 0x0008B000U, 0x0048FE64U, "  STAGE [%8d]");

    smashset::Localization loc;
    const std::size_t count = loc.load_original_japanese_from_bytes(
        pe, [](std::string_view raw) { return "JP:" + std::string(raw); });
    CHECK(count == 3U);
    CHECK(loc.original_japanese_count() == 3U);

    CHECK(loc.toggle_language() == smashset::Language::Japanese);
    CHECK(loc.get(smashset::TextKey::TitleSimpleHeader) == "JP:SYNTH_TITLE");
    CHECK(loc.get(smashset::TextKey::DescTitlePlay) == "JP:SYNTH_PLAY_DESC");
    CHECK(loc.format_stat(smashset::TextKey::StatMaxStage, 42) == "JP:  STAGE [      42]");

    // Keys without a VA override in the synthetic binary must still fall back cleanly to English.
    CHECK(loc.get(smashset::TextKey::HintLangToggle) == "Language: F2 (EN/JA)");
    CHECK(loc.get(smashset::TextKey::KeyItemHintAssign) == "Set Slot: 1 - 8");
}

TEST_CASE("Localization handles invalid or truncated PE buffers gracefully") {
    smashset::Localization loc;
    const std::vector<std::uint8_t> empty;
    const std::vector<std::uint8_t> junk(128, 0xABU);
    CHECK(loc.load_original_japanese_from_bytes(empty) == 0U);
    CHECK(loc.load_original_japanese_from_bytes(junk) == 0U);
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("Localization extracts all original string VAs from local SmashSet.exe when present") {
    const std::filesystem::path exe_path =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "SmashSet.exe";
    if (!std::filesystem::exists(exe_path)) {
        std::cout << "  [SKIP] _original_gamefiles/SmashSet.exe not present.\n";
        return;
    }

    smashset::Localization loc;
    const std::size_t count = loc.load_original_japanese_from_file(exe_path);
    CHECK(count == smashset::kOriginalJaStringRefs.size());
    CHECK(loc.original_japanese_count() == smashset::kOriginalJaStringRefs.size());
}
#endif
