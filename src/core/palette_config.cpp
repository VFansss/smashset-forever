#include "core/palette_config.hpp"

#include <charconv>
#include <cstddef>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>

namespace smashset {

namespace {

[[nodiscard]] bool is_ascii_space(char ch) noexcept {
    const unsigned char uch = static_cast<unsigned char>(ch);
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

[[nodiscard]] Result<std::vector<std::int32_t>> parse_int_list(std::string_view value) {
    std::vector<std::int32_t> result;
    const std::string_view trimmed = trim_ascii(value);
    if (trimmed.empty()) {
        return Result<std::vector<std::int32_t>>::success(std::move(result));
    }

    std::size_t pos = 0;
    while (pos <= trimmed.size()) {
        const std::size_t comma = trimmed.find(',', pos);
        const std::string_view token = trim_ascii(
            comma == std::string_view::npos ? trimmed.substr(pos)
                                            : trimmed.substr(pos, comma - pos));

        if (!token.empty()) {
            std::int32_t parsed = 0;
            const char* begin = token.data();
            const char* end = token.data() + token.size();
            const auto [ptr, ec] = std::from_chars(begin, end, parsed);
            if (ec != std::errc{} || ptr != end) {
                return Result<std::vector<std::int32_t>>::failure(
                    "Invalid integer token in Palette config: " + std::string(token));
            }
            result.push_back(parsed);
        }

        if (comma == std::string_view::npos) {
            break;
        }
        pos = comma + 1U;
    }

    return Result<std::vector<std::int32_t>>::success(std::move(result));
}

}  // namespace

Result<std::vector<StageStyle>> parse_palette_config(std::string_view raw_bytes) {
    std::vector<StageStyle> styles;
    std::optional<StageStyle> current;

    std::size_t line_start = 0;
    while (line_start <= raw_bytes.size()) {
        const std::size_t newline = raw_bytes.find('\n', line_start);
        const std::string_view raw_line =
            newline == std::string_view::npos ? raw_bytes.substr(line_start)
                                              : raw_bytes.substr(line_start, newline - line_start);
        const std::string_view line = trim_ascii(raw_line);

        if (!line.empty() && line.front() == '#') {
            const std::size_t colon = line.find(':');
            if (colon == std::string_view::npos) {
                return Result<std::vector<StageStyle>>::failure(
                    "Malformed Palette directive missing ':': " + std::string(line));
            }

            const std::string_view key = trim_ascii(line.substr(0, colon));
            const std::string_view val = trim_ascii(line.substr(colon + 1U));

            if (key == "#NAME") {
                if (current.has_value()) {
                    styles.push_back(std::move(*current));
                }
                StageStyle next;
                next.name = std::string(val);
                current = std::move(next);
            } else {
                if (!current.has_value()) {
                    return Result<std::vector<StageStyle>>::failure(
                        "Palette directive appeared before #NAME: " + std::string(key));
                }

                auto parsed_list = parse_int_list(val);
                if (!parsed_list.ok()) {
                    return Result<std::vector<StageStyle>>::failure(parsed_list.error());
                }

                if (key == "#BK_NORMAL") {
                    current->bk_normal = std::move(parsed_list.value());
                } else if (key == "#BK_HARD") {
                    current->bk_hard = std::move(parsed_list.value());
                } else if (key == "#BK_BOMB") {
                    current->bk_bomb = std::move(parsed_list.value());
                } else if (key == "#FL_NORMAL") {
                    current->fl_normal = std::move(parsed_list.value());
                } else if (key == "#WALL") {
                    current->wall = std::move(parsed_list.value());
                }
            }
        }

        if (newline == std::string_view::npos) {
            break;
        }
        line_start = newline + 1U;
    }

    if (current.has_value()) {
        styles.push_back(std::move(*current));
    }

    if (styles.empty()) {
        return Result<std::vector<StageStyle>>::failure(
            "Palette config did not define any stage styles.");
    }

    return Result<std::vector<StageStyle>>::success(std::move(styles));
}

Result<std::vector<StageStyle>> load_palette_config(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return Result<std::vector<StageStyle>>::failure("Failed to open Palette config: " +
                                                        path.string());
    }

    const std::ifstream::pos_type size = file.tellg();
    if (size < 0) {
        return Result<std::vector<StageStyle>>::failure("Failed to get Palette config size: " +
                                                        path.string());
    }

    std::string raw(static_cast<std::size_t>(size), '\0');
    file.seekg(0, std::ios::beg);
    if (!raw.empty() && !file.read(raw.data(), static_cast<std::streamsize>(raw.size()))) {
        return Result<std::vector<StageStyle>>::failure("Failed to read Palette config: " +
                                                        path.string());
    }

    return parse_palette_config(raw);
}

}  // namespace smashset
