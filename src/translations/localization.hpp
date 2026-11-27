#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "translations/text_keys.hpp"

namespace smashset {

class IAssetSource;

/// Manages built-in (EN/JA/IT) and external Lang/ translations plus PE VA extraction.
class Localization {
public:
    using ShiftJisDecoder = std::function<std::string(std::string_view)>;

    struct CustomLanguage {
        std::string code;
        std::string display_name;
        std::array<std::string, static_cast<std::size_t>(TextKey::kCount)> overrides;
    };

    void reset() noexcept;

    void set_language(Language lang) noexcept;
    [[nodiscard]] Language language() const noexcept { return language_; }
    [[nodiscard]] std::string_view language_code() const noexcept;
    [[nodiscard]] std::string_view language_display_name() const noexcept;
    bool set_language_by_code(std::string_view code) noexcept;
    void cycle_language(int delta = 1) noexcept;
    Language toggle_language() noexcept;

    [[nodiscard]] std::size_t available_language_count() const noexcept {
        return 3U + custom_languages_.size();
    }
    [[nodiscard]] const std::vector<CustomLanguage>& custom_languages() const noexcept {
        return custom_languages_;
    }

    std::size_t load_original_japanese_from_bytes(std::span<const std::uint8_t> pe_bytes,
                                                  const ShiftJisDecoder& decoder = {});
    std::size_t load_original_japanese_from_file(const std::filesystem::path& exe_path,
                                                 const ShiftJisDecoder& decoder = {});

    bool load_external_language_from_text(std::string_view code, std::string_view utf8_text);
    std::size_t load_external_languages_from_directory(const std::filesystem::path& lang_dir);
    std::size_t load_external_languages_from_source(const IAssetSource& source);

    [[nodiscard]] std::size_t original_japanese_count() const noexcept;

    [[nodiscard]] std::string_view get(TextKey key) const noexcept;
    [[nodiscard]] std::string_view get(Language lang, TextKey key) const noexcept;
    [[nodiscard]] std::string format_stat(TextKey key, std::int32_t value) const;

private:
    Language language_ = Language::English;
    std::size_t active_custom_index_ = 0;
    std::array<std::string, static_cast<std::size_t>(TextKey::kCount)> ja_overrides_;
    std::array<std::array<std::string, static_cast<std::size_t>(TextKey::kCount)>, 3U>
        builtin_overrides_;
    std::vector<CustomLanguage> custom_languages_;
};

}  // namespace smashset
