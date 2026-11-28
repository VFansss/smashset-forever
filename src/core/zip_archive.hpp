#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/types.hpp"

namespace smashset {

struct ZipEntryInfo {
    std::string normalized_path;
    std::uint16_t compression_method = 0;
    std::uint32_t crc32 = 0;
    std::uint32_t compressed_size = 0;
    std::uint32_t uncompressed_size = 0;
    std::uint32_t local_header_offset = 0;
};

/// Minimal zero-dependency read-only ZIP archive reader (Store + RFC 1951 Deflate).
class ZipArchive {
public:
    ZipArchive() = default;

    [[nodiscard]] static Result<ZipArchive> open(std::vector<std::uint8_t> archive_bytes);
    [[nodiscard]] static Result<ZipArchive> open_view(std::span<const std::uint8_t> borrowed_bytes);
    [[nodiscard]] static Result<ZipArchive> open_file(const std::filesystem::path& zip_path);

    [[nodiscard]] bool empty() const noexcept { return entries_.empty(); }
    [[nodiscard]] std::size_t entry_count() const noexcept { return entries_.size(); }
    [[nodiscard]] std::string_view detected_root_prefix() const noexcept { return root_prefix_; }

    [[nodiscard]] const ZipEntryInfo* find_entry(std::string_view relative_path) const noexcept;
    [[nodiscard]] bool exists(std::string_view relative_path) const noexcept;
    [[nodiscard]] std::vector<std::string> list_entries(std::string_view prefix) const;
    [[nodiscard]] Result<std::vector<std::uint8_t>> extract_entry(
        std::string_view relative_path) const;

    [[nodiscard]] static std::uint32_t crc32(std::span<const std::uint8_t> data) noexcept;

private:
    [[nodiscard]] static Result<ZipArchive> parse_index(std::vector<std::uint8_t> owned,
                                                        std::span<const std::uint8_t> borrowed);

    [[nodiscard]] std::span<const std::uint8_t> raw_bytes() const noexcept {
        return owned_bytes_.empty() ? borrowed_bytes_
                                    : std::span<const std::uint8_t>(owned_bytes_);
    }

    std::vector<std::uint8_t> owned_bytes_;
    std::span<const std::uint8_t> borrowed_bytes_;
    std::vector<ZipEntryInfo> entries_;
    std::string root_prefix_;
};

/// Inflates raw RFC 1951 Deflate bytes given the expected uncompressed size.
[[nodiscard]] Result<std::vector<std::uint8_t>> inflate_raw_deflate(
    std::span<const std::uint8_t> compressed,
    std::size_t expected_uncompressed_size);

}  // namespace smashset
