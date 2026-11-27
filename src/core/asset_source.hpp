#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/asset_locator.hpp"
#include "core/types.hpp"
#include "core/zip_archive.hpp"

namespace smashset {

/// Unified read-only virtual filesystem abstraction for game assets across disk, ZIP, and bundles.
class IAssetSource {
public:
    virtual ~IAssetSource() = default;

    [[nodiscard]] virtual std::string describe() const = 0;
    [[nodiscard]] virtual bool exists(std::string_view relative_path) const = 0;
    [[nodiscard]] virtual std::vector<std::string> list_files(std::string_view prefix) const = 0;
    [[nodiscard]] virtual Result<std::vector<std::uint8_t>> read_bytes(
        std::string_view relative_path) const = 0;

    /// Returns a host filesystem path when directly backed by an unpacked folder (else nullopt).
    [[nodiscard]] virtual std::optional<std::filesystem::path> resolve_filesystem_path(
        std::string_view relative_path) const = 0;
};

/// Disk directory asset source backed by case-insensitive AssetLocator lookup.
class DirectoryAssetSource final : public IAssetSource {
public:
    explicit DirectoryAssetSource(std::filesystem::path data_root);

    [[nodiscard]] const AssetLocator& locator() const noexcept { return locator_; }
    [[nodiscard]] std::string describe() const override;
    [[nodiscard]] bool exists(std::string_view relative_path) const override;
    [[nodiscard]] std::vector<std::string> list_files(std::string_view prefix) const override;
    [[nodiscard]] Result<std::vector<std::uint8_t>> read_bytes(
        std::string_view relative_path) const override;
    [[nodiscard]] std::optional<std::filesystem::path> resolve_filesystem_path(
        std::string_view relative_path) const override;

private:
    AssetLocator locator_;
};

/// In-memory ZIP archive asset source (from a user-supplied .zip or opt-in private bundle).
class ZipAssetSource final : public IAssetSource {
public:
    ZipAssetSource(ZipArchive archive, std::string source_label);

    [[nodiscard]] const ZipArchive& archive() const noexcept { return archive_; }
    [[nodiscard]] std::string describe() const override;
    [[nodiscard]] bool exists(std::string_view relative_path) const override;
    [[nodiscard]] std::vector<std::string> list_files(std::string_view prefix) const override;
    [[nodiscard]] Result<std::vector<std::uint8_t>> read_bytes(
        std::string_view relative_path) const override;
    [[nodiscard]] std::optional<std::filesystem::path> resolve_filesystem_path(
        std::string_view relative_path) const override;

private:
    ZipArchive archive_;
    std::string source_label_;
};

/// Returns true if `path` is an existing regular file with a `.zip` extension or ZIP magic bytes.
[[nodiscard]] bool is_zip_archive_path(const std::filesystem::path& path);

}  // namespace smashset
