#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>

#include "translations/text_keys.hpp"

namespace smashset {

/// Manages key-value English translations and optional runtime-extracted Japanese strings.
class Localization {
public:
    using ShiftJisDecoder = std::function<std::string(std::string_view)>;

    void reset() noexcept;

    void set_language(Language lang) noexcept { language_ = lang; }
    [[nodiscard]] Language language() const noexcept { return language_; }
    Language toggle_language() noexcept;

    std::size_t load_original_japanese_from_bytes(std::span<const std::uint8_t> pe_bytes,
                                                  const ShiftJisDecoder& decoder = {});
    std::size_t load_original_japanese_from_file(const std::filesystem::path& exe_path,
                                                 const ShiftJisDecoder& decoder = {});

    [[nodiscard]] std::size_t original_japanese_count() const noexcept;

    [[nodiscard]] std::string_view get(TextKey key) const noexcept;
    [[nodiscard]] std::string_view get(Language lang, TextKey key) const noexcept;
    [[nodiscard]] std::string format_stat(TextKey key, std::int32_t value) const;

private:
    Language language_ = Language::English;
    std::array<std::string, static_cast<std::size_t>(TextKey::kCount)> ja_overrides_;
};

}  // namespace smashset
