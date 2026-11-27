#include <filesystem>
#include <iostream>
#include <string>

#include "core/shift_jis.hpp"
#include "test_harness.hpp"
#include "translations/localization.hpp"
#include "translations/original_text_map.hpp"

TEST_CASE("Portable Shift-JIS decoder handles ASCII, halfwidth katakana, kanji, and symbols") {
    // Pure ASCII passes through unchanged.
    CHECK(smashset::decode_shift_jis_to_utf8("SmashSet v2.3") == "SmashSet v2.3");

    // Halfwidth katakana: 0xB1 ('ｱ' = U+FF71), 0xB2 ('ｲ' = U+FF72).
    const std::string halfwidth_kana("\xB1\xB2", 2U);
    CHECK(smashset::decode_shift_jis_to_utf8(halfwidth_kana) == "\xEF\xBD\xB1\xEF\xBD\xB2");

    // Hiragana "あ" (0x82 0xA0 -> U+3042) + Kanji "日" (0x93 0xFA -> U+65E5) + "本" (0x96 0x7B -> U+672C).
    const std::string jp("\x82\xA0\x93\xFA\x96\x7B", 6U);
    CHECK(smashset::decode_shift_jis_to_utf8(jp) == "\xE3\x81\x82\xE6\x97\xA5\xE6\x9C\xAC");

    // CP932 symbols: "×" (0x81 0x7E -> U+00D7), "♪" (0x81 0xF4 -> U+266A).
    const std::string syms("\x81\x7E\x81\xF4", 4U);
    CHECK(smashset::decode_shift_jis_to_utf8(syms) == "\xC3\x97\xE2\x99\xAA");
}

TEST_CASE("Portable Shift-JIS decoder recovers gracefully from truncated or invalid byte sequences") {
    // Trailing lone lead byte 0x82 -> U+FFFD.
    const std::string truncated("A\x82", 2U);
    CHECK(smashset::decode_shift_jis_to_utf8(truncated) == "A\xEF\xBF\xBD");

    // Invalid trail byte 0x7F after lead byte 0x82 -> emits replacement for lead byte and preserves 0x7F + Z (matching CP932).
    const std::string bad_trail("\x82\x7F" "Z", 3U);
    CHECK(smashset::decode_shift_jis_to_utf8(bad_trail) == "\xEF\xBF\xBD\x7F" "Z");

    // Unassigned byte 0xFD -> U+FFFD.
    const std::string unassigned("\xFD", 1U);
    CHECK(smashset::decode_shift_jis_to_utf8(unassigned) == "\xEF\xBF\xBD");
}

#ifdef SMASHSET_REPO_ROOT
TEST_CASE("Portable Shift-JIS decodes all 249 strings from local SmashSet.exe without replacement chars") {
    const std::filesystem::path exe_path =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles" / "SmashSet.exe";
    if (!std::filesystem::exists(exe_path)) {
        std::cout << "  [SKIP] _original_gamefiles/SmashSet.exe not present.\n";
        return;
    }

    smashset::Localization loc;
    const std::size_t count = loc.load_original_japanese_from_file(exe_path);
    REQUIRE(count == smashset::kOriginalJaStringRefs.size());
    for (const auto& ref : smashset::kOriginalJaStringRefs) {
        const std::string_view utf8 = loc.get(smashset::Language::Japanese, ref.key);
        CHECK(!utf8.empty());
        CHECK(utf8.find("\xEF\xBF\xBD") == std::string_view::npos);
    }
}
#endif
