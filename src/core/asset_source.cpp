#include "core/asset_source.hpp"

#include <array>
#include <fstream>
#include <system_error>

#include "core/binary_io.hpp"

namespace smashset {

namespace {

[[nodiscard]] bool ascii_iequals_ext(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        auto ca = static_cast<unsigned char>(a[i]);
        auto cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') {
            ca = static_cast<unsigned char>(ca + ('a' - 'A'));
        }
        if (cb >= 'A' && cb <= 'Z') {
            cb = static_cast<unsigned char>(cb + ('a' - 'A'));
        }
        if (ca != cb) {
            return false;
        }
    }
    return true;
}

}  // namespace

DirectoryAssetSource::DirectoryAssetSource(std::filesystem::path data_root)
    : locator_(std::move(data_root)) {}

std::string DirectoryAssetSource::describe() const {
    return locator_.data_root().string();
}

bool DirectoryAssetSource::exists(std::string_view relative_path) const {
    const auto resolved = locator_.resolve(relative_path);
    if (!resolved.has_value()) {
        return false;
    }
    std::error_code ec;
    return std::filesystem::is_regular_file(*resolved, ec);
}

Result<std::vector<std::uint8_t>> DirectoryAssetSource::read_bytes(
    std::string_view relative_path) const {
    const auto resolved = locator_.resolve(relative_path);
    if (!resolved.has_value()) {
        return Result<std::vector<std::uint8_t>>::failure(
            "Asset not found under directory source: " + std::string(relative_path));
    }
    return detail::read_binary_file(*resolved, "asset");
}

std::optional<std::filesystem::path> DirectoryAssetSource::resolve_filesystem_path(
    std::string_view relative_path) const {
    return locator_.resolve(relative_path);
}

ZipAssetSource::ZipAssetSource(ZipArchive archive, std::string source_label)
    : archive_(std::move(archive)), source_label_(std::move(source_label)) {}

std::string ZipAssetSource::describe() const {
    return source_label_;
}

bool ZipAssetSource::exists(std::string_view relative_path) const {
    return archive_.exists(relative_path);
}

Result<std::vector<std::uint8_t>> ZipAssetSource::read_bytes(
    std::string_view relative_path) const {
    return archive_.extract_entry(relative_path);
}

std::optional<std::filesystem::path> ZipAssetSource::resolve_filesystem_path(
    std::string_view relative_path) const {
    (void)relative_path;
    return std::nullopt;
}

bool is_zip_archive_path(const std::filesystem::path& path) {
    if (path.empty()) {
        return false;
    }
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        return false;
    }
    if (ascii_iequals_ext(path.extension().string(), ".zip")) {
        return true;
    }

    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        return false;
    }
    std::array<char, 4> magic{};
    ifs.read(magic.data(), static_cast<std::streamsize>(magic.size()));
    if (ifs.gcount() < 4) {
        return false;
    }
    return magic[0] == 'P' && magic[1] == 'K' &&
           ((magic[2] == 3 && magic[3] == 4) || (magic[2] == 5 && magic[3] == 6));
}

}  // namespace smashset
