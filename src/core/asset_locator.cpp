#include "core/asset_locator.hpp"

#include <cstddef>
#include <string>
#include <system_error>
#include <vector>

namespace smashset {

namespace {

[[nodiscard]] unsigned char ascii_lower(unsigned char ch) noexcept {
    if (ch >= 'A' && ch <= 'Z') {
        return static_cast<unsigned char>(ch + ('a' - 'A'));
    }
    return ch;
}

[[nodiscard]] bool ascii_iequals(std::string_view lhs, std::string_view rhs) noexcept {
    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (std::size_t i = 0; i < lhs.size(); ++i) {
        if (ascii_lower(static_cast<unsigned char>(lhs[i])) !=
            ascii_lower(static_cast<unsigned char>(rhs[i]))) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::vector<std::string_view> split_rel_path(std::string_view rel) {
    std::vector<std::string_view> parts;
    std::size_t pos = 0;
    while (pos < rel.size()) {
        while (pos < rel.size() && (rel[pos] == '/' || rel[pos] == '\\')) {
            ++pos;
        }
        if (pos >= rel.size()) {
            break;
        }
        std::size_t end = pos;
        while (end < rel.size() && rel[end] != '/' && rel[end] != '\\') {
            ++end;
        }
        const std::string_view part = rel.substr(pos, end - pos);
        if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
        pos = end;
    }
    return parts;
}

[[nodiscard]] bool is_dir_ci(const std::filesystem::path& root, std::string_view rel) {
    const AssetLocator loc(root);
    const auto resolved = loc.resolve(rel);
    if (!resolved.has_value()) {
        return false;
    }
    std::error_code ec;
    return std::filesystem::is_directory(*resolved, ec);
}

[[nodiscard]] std::optional<std::filesystem::path> normalize_candidate(
    const std::filesystem::path& candidate) {
    if (candidate.empty()) {
        return std::nullopt;
    }
    if (is_dir_ci(candidate, "Data/BMP")) {
        return candidate;
    }
    // Convenience when caller passes .../Data directly.
    if (ascii_iequals(candidate.filename().string(), "Data") && is_dir_ci(candidate, "BMP")) {
        return candidate.parent_path();
    }
    return std::nullopt;
}

}  // namespace

AssetLocator::AssetLocator(std::filesystem::path data_root)
    : data_root_(std::move(data_root)) {}

std::optional<std::filesystem::path> AssetLocator::discover_data_root(
    std::optional<std::filesystem::path> cli_override,
    std::optional<std::filesystem::path> env_override,
    const std::filesystem::path& working_dir) {
    if (cli_override.has_value()) {
        if (auto match = normalize_candidate(*cli_override)) {
            return match;
        }
    }

    if (env_override.has_value()) {
        if (auto match = normalize_candidate(*env_override)) {
            return match;
        }
    }

    if (auto match = normalize_candidate(working_dir)) {
        return match;
    }

    if (!working_dir.empty()) {
        const std::filesystem::path dev_fallback = working_dir / "_original_gamefiles";
        if (auto match = normalize_candidate(dev_fallback)) {
            return match;
        }
    }

    return std::nullopt;
}

std::optional<std::filesystem::path> AssetLocator::resolve(std::string_view relative_path) const {
    if (data_root_.empty()) {
        return std::nullopt;
    }

    std::error_code ec;
    if (!std::filesystem::is_directory(data_root_, ec)) {
        return std::nullopt;
    }

    std::filesystem::path current = data_root_;
    const std::vector<std::string_view> components = split_rel_path(relative_path);
    for (const std::string_view part : components) {
        if (part == "..") {
            return std::nullopt;
        }

        const std::filesystem::path exact = current / std::string(part);
        if (std::filesystem::exists(exact, ec)) {
            current = exact;
            continue;
        }

        bool found = false;
        for (const auto& entry : std::filesystem::directory_iterator(current, ec)) {
            if (ec) {
                break;
            }
            const std::string entry_name = entry.path().filename().string();
            if (ascii_iequals(entry_name, part)) {
                current = entry.path();
                found = true;
                break;
            }
        }
        if (!found) {
            return std::nullopt;
        }
    }

    return current;
}

Result<AssetReport> AssetLocator::validate_layout() const {
    if (data_root_.empty()) {
        return Result<AssetReport>::failure("Asset root path is empty.");
    }

    std::error_code ec;
    AssetReport report;
    report.data_root = data_root_;

    if (const auto bmp = resolve("Data/BMP")) {
        report.has_bmp_dir = std::filesystem::is_directory(*bmp, ec);
    }
    if (const auto wave = resolve("Data/WAVE")) {
        report.has_wave_dir = std::filesystem::is_directory(*wave, ec);
    }
    if (const auto midi = resolve("Data/MIDI")) {
        report.has_midi_dir = std::filesystem::is_directory(*midi, ec);
    }

    if (!report.has_bmp_dir || !report.has_wave_dir || !report.has_midi_dir) {
        return Result<AssetReport>::failure(
            "Incomplete SmashSet data layout under: " + data_root_.string());
    }

    return Result<AssetReport>::success(std::move(report));
}

}  // namespace smashset
