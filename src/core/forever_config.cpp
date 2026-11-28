#include "core/forever_config.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <span>

#include "core/binary_io.hpp"

namespace smashset {

namespace {

[[nodiscard]] unsigned char ascii_lower(unsigned char ch) noexcept {
    if (ch >= 'A' && ch <= 'Z') {
        return static_cast<unsigned char>(ch + ('a' - 'A'));
    }
    return ch;
}

[[nodiscard]] bool is_ascii_space(char ch) noexcept {
    const auto uch = static_cast<unsigned char>(ch);
    return uch == ' ' || uch == '\t' || uch == '\r' || uch == '\n';
}

[[nodiscard]] std::string_view trim_ascii(std::string_view sv) noexcept {
    while (!sv.empty() && is_ascii_space(sv.front())) {
        sv.remove_prefix(1);
    }
    while (!sv.empty() && is_ascii_space(sv.back())) {
        sv.remove_suffix(1);
    }
    return sv;
}

[[nodiscard]] bool ascii_iequals(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(static_cast<unsigned char>(a[i])) !=
            ascii_lower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::string normalize_custom_code(std::string_view raw) {
    if (raw.size() < 2U || raw.size() > 16U) {
        return {};
    }
    std::string out;
    out.reserve(raw.size());
    for (const char ch : raw) {
        const auto uch = ascii_lower(static_cast<unsigned char>(ch));
        const bool ok =
            (uch >= 'a' && uch <= 'z') || (uch >= '0' && uch <= '9') || uch == '_' || uch == '-';
        if (!ok) {
            return {};
        }
        out.push_back(static_cast<char>(uch));
    }
    return out;
}

}  // namespace

ForeverConfig default_forever_config() noexcept {
    return ForeverConfig{};
}

std::string_view ForeverConfig::effective_language_code() const noexcept {
    switch (language) {
        case Language::Japanese:
            return "ja";
        case Language::Italian:
            return "it";
        case Language::Custom:
            if (!custom_language_code.empty()) {
                return custom_language_code;
            }
            return "en";
        case Language::English:
        default:
            return "en";
    }
}

void ForeverConfig::set_language_from_code(std::string_view code) {
    const std::string_view trimmed = trim_ascii(code);
    if (ascii_iequals(trimmed, "ja") || ascii_iequals(trimmed, "jp") ||
        ascii_iequals(trimmed, "japanese")) {
        language = Language::Japanese;
        custom_language_code.clear();
        return;
    }
    if (ascii_iequals(trimmed, "it") || ascii_iequals(trimmed, "italian") ||
        ascii_iequals(trimmed, "italiano")) {
        language = Language::Italian;
        custom_language_code.clear();
        return;
    }
    if (ascii_iequals(trimmed, "en") || ascii_iequals(trimmed, "english")) {
        language = Language::English;
        custom_language_code.clear();
        return;
    }

    const std::string normalized = normalize_custom_code(trimmed);
    if (!normalized.empty()) {
        language = Language::Custom;
        custom_language_code = normalized;
    }
}

Result<ForeverConfig> parse_forever_config(std::string_view raw_text) {
    ForeverConfig out = default_forever_config();

    std::size_t pos = 0;
    while (pos <= raw_text.size()) {
        const std::size_t nl = raw_text.find('\n', pos);
        const std::string_view raw_line =
            nl == std::string_view::npos ? raw_text.substr(pos) : raw_text.substr(pos, nl - pos);
        const std::string_view line = trim_ascii(raw_line);

        if (!line.empty() && line.front() != '#' && line.front() != ';') {
            const std::size_t eq = line.find('=');
            if (eq == std::string_view::npos) {
                return Result<ForeverConfig>::failure(
                    "Malformed Forever.dat line missing '=': " + std::string(line));
            }
            const std::string_view key = trim_ascii(line.substr(0, eq));
            const std::string_view val = trim_ascii(line.substr(eq + 1U));

            if (ascii_iequals(key, "version")) {
                std::int32_t parsed = 0;
                const auto [ptr, ec] = std::from_chars(val.data(), val.data() + val.size(), parsed);
                if (ec != std::errc{} || ptr != val.data() + val.size() || parsed < 1) {
                    return Result<ForeverConfig>::failure("Invalid Forever.dat version: " +
                                                          std::string(val));
                }
                out.format_version = parsed;
            } else if (ascii_iequals(key, "language")) {
                out.set_language_from_code(val);
            } else if (ascii_iequals(key, "fullscreen")) {
                if (ascii_iequals(val, "true") || ascii_iequals(val, "1") ||
                    ascii_iequals(val, "on") || ascii_iequals(val, "yes")) {
                    out.fullscreen = true;
                } else if (ascii_iequals(val, "false") || ascii_iequals(val, "0") ||
                           ascii_iequals(val, "off") || ascii_iequals(val, "no")) {
                    out.fullscreen = false;
                }
            }
        }

        if (nl == std::string_view::npos) {
            break;
        }
        pos = nl + 1U;
    }

    return Result<ForeverConfig>::success(out);
}

std::string serialize_forever_config(const ForeverConfig& cfg) {
    std::string out;
    out += "# SmashSet Forever engine settings (kept separate from original Save/*.sav files)\n";
    out += "version=";
    out += std::to_string(cfg.format_version);
    out += '\n';
    out += "language=";
    out.append(cfg.effective_language_code());
    out += '\n';
    out += "fullscreen=";
    out += (cfg.fullscreen ? "true" : "false");
    out += '\n';
    return out;
}

Result<ForeverConfig> load_forever_config_from_file(const std::filesystem::path& path) {
    auto bytes = detail::read_binary_file(path, "Forever.dat");
    if (!bytes.ok()) {
        return Result<ForeverConfig>::failure(bytes.error());
    }
    const std::string_view text(reinterpret_cast<const char*>(bytes.value().data()),
                                bytes.value().size());
    return parse_forever_config(text);
}

Result<bool> save_forever_config_to_file(const std::filesystem::path& path,
                                         const ForeverConfig& cfg) {
    const std::string serialized = serialize_forever_config(cfg);
    const std::span<const std::uint8_t> bytes(
        reinterpret_cast<const std::uint8_t*>(serialized.data()), serialized.size());
    return detail::write_binary_file(path, bytes, "Forever.dat");
}

}  // namespace smashset
