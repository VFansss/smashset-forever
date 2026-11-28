#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "core/asset_source.hpp"
#include "core/zip_archive.hpp"
#include "test_harness.hpp"
#include "translations/localization.hpp"
#include "translations/original_text_map.hpp"
#include "translations/text_keys.hpp"
#include "translations/translations_en.hpp"
#include "translations/translations_it.hpp"
#include "translations/translations_ja_extra.hpp"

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

[[nodiscard]] std::vector<std::uint8_t> build_store_zip(
    const std::vector<std::pair<std::string, std::string>>& entries) {
    std::vector<std::uint8_t> out;
    std::vector<std::uint8_t> central;

    for (const auto& [name, content] : entries) {
        const std::vector<std::uint8_t> data(content.begin(), content.end());
        const std::uint32_t crc = smashset::ZipArchive::crc32(data);
        const auto local_off = static_cast<std::uint32_t>(out.size());
        const auto nlen = static_cast<std::uint16_t>(name.size());
        const auto dlen = static_cast<std::uint32_t>(data.size());

        out.insert(out.end(), {0x50, 0x4B, 0x03, 0x04});
        out.resize(out.size() + 26U, 0U);
        write_u16(out, local_off + 4U, 20U);
        write_u32(out, local_off + 14U, crc);
        write_u32(out, local_off + 18U, dlen);
        write_u32(out, local_off + 22U, dlen);
        write_u16(out, local_off + 26U, nlen);
        out.insert(out.end(), name.begin(), name.end());
        out.insert(out.end(), data.begin(), data.end());

        const std::size_t ch_off = central.size();
        central.insert(central.end(), {0x50, 0x4B, 0x01, 0x02});
        central.resize(central.size() + 42U, 0U);
        write_u16(central, ch_off + 4U, 20U);
        write_u16(central, ch_off + 6U, 20U);
        write_u32(central, ch_off + 16U, crc);
        write_u32(central, ch_off + 20U, dlen);
        write_u32(central, ch_off + 24U, dlen);
        write_u16(central, ch_off + 28U, nlen);
        write_u32(central, ch_off + 42U, local_off);
        central.insert(central.end(), name.begin(), name.end());
    }

    const auto cd_off = static_cast<std::uint32_t>(out.size());
    const auto cd_sz = static_cast<std::uint32_t>(central.size());
    out.insert(out.end(), central.begin(), central.end());
    const std::size_t eocd = out.size();
    out.insert(out.end(), {0x50, 0x4B, 0x05, 0x06});
    out.resize(out.size() + 18U, 0U);
    write_u16(out, eocd + 8U, static_cast<std::uint16_t>(entries.size()));
    write_u16(out, eocd + 10U, static_cast<std::uint16_t>(entries.size()));
    write_u32(out, eocd + 12U, cd_sz);
    write_u32(out, eocd + 16U, cd_off);
    return out;
}

}  // namespace

TEST_CASE("Localization defaults to English and keeps EN/IT/TextKey alignment exact") {
    smashset::Localization loc;
    CHECK(loc.language() == smashset::Language::English);
    CHECK(loc.language_code() == "en");
    CHECK(loc.original_japanese_count() == 0U);

    for (std::uint16_t i = 0; i < static_cast<std::uint16_t>(smashset::TextKey::kCount); ++i) {
        const auto key = static_cast<smashset::TextKey>(i);
        CHECK(smashset::kEnglishTranslations[i].key == key);
        CHECK(smashset::kItalianTranslations[i].key == key);
        CHECK(!smashset::text_key_name(key).empty());
        CHECK(smashset::parse_text_key(smashset::text_key_name(key)) == key);
        CHECK(!loc.get(smashset::Language::English, key).empty());
        CHECK(!loc.get(smashset::Language::Italian, key).empty());
        CHECK(!loc.get(key).empty());
    }

    std::set<smashset::TextKey> seen_keys;
    for (const auto& ref : smashset::kOriginalJaStringRefs) {
        CHECK(static_cast<std::size_t>(ref.key) <
              static_cast<std::size_t>(smashset::TextKey::kCount));
        CHECK(seen_keys.insert(ref.key).second);
    }

    // Japanese extra engine UI labels stay distinct from original copyright VA strings.
    for (const auto& extra : smashset::kJapaneseExtraTranslations) {
        CHECK(seen_keys.count(extra.key) == 0U);
        CHECK(!loc.get(smashset::Language::Japanese, extra.key).empty());
    }
}

TEST_CASE("Localization format_stat safely renders integer placeholders in EN and IT") {
    smashset::Localization loc;
    CHECK(loc.format_stat(smashset::TextKey::StatMaxStage, 12) == "  MAX STAGE [      12]");
    CHECK(loc.format_stat(smashset::TextKey::StatMaxScore, 0) == "  MAX SCORE [       0]");

    CHECK(loc.set_language_by_code("it"));
    CHECK(loc.language() == smashset::Language::Italian);
    CHECK(loc.format_stat(smashset::TextKey::StatMaxStage, 12) == "  LIVELLO MAX [      12]");
}

TEST_CASE("Localization extracts VA strings, cycles EN->JA->IT, and loads external Lang files") {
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
    // Non-original UI addition uses kJapaneseExtraTranslations cleanly.
    CHECK(loc.get(smashset::TextKey::OptionLabelLanguage) == "\xE8\xA8\x80\xE8\xAA\x9E");
    CHECK(loc.get(smashset::TextKey::KeyItemHintAssign) == "Set Slot: 1 - 8");

    CHECK(loc.toggle_language() == smashset::Language::Italian);
    CHECK(loc.get(smashset::TextKey::DescTitleOption) == "[OPTION] Impostazioni Gioco e Lingua");
    CHECK(loc.toggle_language() == smashset::Language::English);
    CHECK(loc.get(smashset::TextKey::HintLangToggle) == "Language: F2");

    // Load external Lang/es.txt from ZipAssetSource with BOM and comments.
    const std::string es_text =
        "\xEF\xBB\xBF# Community Spanish sample\n"
        "@name = Espa\xC3\xB1ol\n"
        "DescTitlePlay=[PLAY] Rompebloques (1P)\n"
        "StatMaxStage=  NIVEL [%8d]\n";
    auto zip_res = smashset::ZipArchive::open(build_store_zip({{"Lang/es.txt", es_text}}));
    REQUIRE(zip_res.ok());
    const smashset::ZipAssetSource src(std::move(zip_res.value()), "mem.zip");
    CHECK(loc.load_external_languages_from_source(src) == 1U);
    CHECK(loc.available_language_count() == 4U);

    REQUIRE(loc.set_language_by_code("es"));
    CHECK(loc.language() == smashset::Language::Custom);
    CHECK(loc.language_code() == "es");
    CHECK(loc.language_display_name() == "Espa\xC3\xB1ol");
    CHECK(loc.get(smashset::TextKey::DescTitlePlay) == "[PLAY] Rompebloques (1P)");
    CHECK(loc.format_stat(smashset::TextKey::StatMaxStage, 7) == "  NIVEL [       7]");
    // Missing key in custom file falls back cleanly to English.
    CHECK(loc.get(smashset::TextKey::HintBack) == "Back: ESC");

    loc.cycle_language(+1);
    CHECK(loc.language() == smashset::Language::English);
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
