#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "core/types.hpp"

namespace smashset::detail {

[[nodiscard]] inline std::uint16_t read_le_u16(std::span<const std::uint8_t> bytes,
                                                std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(bytes[offset]) |
        (static_cast<std::uint16_t>(bytes[offset + 1U]) << 8U));
}

[[nodiscard]] inline std::uint32_t read_le_u32(std::span<const std::uint8_t> bytes,
                                                std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(bytes[offset]) |
           (static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U) |
           (static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U) |
           (static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U);
}

[[nodiscard]] inline std::int32_t read_le_i32(std::span<const std::uint8_t> bytes,
                                              std::size_t offset) noexcept {
    return static_cast<std::int32_t>(read_le_u32(bytes, offset));
}

inline void write_le_i32(std::span<std::uint8_t> bytes,
                         std::size_t offset,
                         std::int32_t value) noexcept {
    const auto raw = static_cast<std::uint32_t>(value);
    bytes[offset] = static_cast<std::uint8_t>(raw & 0xFFU);
    bytes[offset + 1U] = static_cast<std::uint8_t>((raw >> 8U) & 0xFFU);
    bytes[offset + 2U] = static_cast<std::uint8_t>((raw >> 16U) & 0xFFU);
    bytes[offset + 3U] = static_cast<std::uint8_t>((raw >> 24U) & 0xFFU);
}

[[nodiscard]] inline Result<std::vector<std::uint8_t>> read_binary_file(
    const std::filesystem::path& path,
    std::string_view label) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return Result<std::vector<std::uint8_t>>::failure(
            "Failed to open " + std::string(label) + " file: " + path.string());
    }

    const std::ifstream::pos_type size = file.tellg();
    if (size < 0) {
        return Result<std::vector<std::uint8_t>>::failure(
            "Failed to determine " + std::string(label) + " file size: " + path.string());
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    file.seekg(0, std::ios::beg);
    if (!bytes.empty() &&
        !file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
        return Result<std::vector<std::uint8_t>>::failure(
            "Failed to read " + std::string(label) + " file: " + path.string());
    }

    return Result<std::vector<std::uint8_t>>::success(std::move(bytes));
}

[[nodiscard]] inline Result<bool> write_binary_file(const std::filesystem::path& path,
                                                    std::span<const std::uint8_t> bytes,
                                                    std::string_view label) {
    const std::filesystem::path parent = path.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(parent, ec);
        if (ec) {
            return Result<bool>::failure("Failed to create parent directory for " +
                                         std::string(label) + ": " + ec.message());
        }
    }

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
        return Result<bool>::failure(
            "Failed to open " + std::string(label) + " file for writing: " + path.string());
    }

    if (!bytes.empty() &&
        !file.write(reinterpret_cast<const char*>(bytes.data()),
                    static_cast<std::streamsize>(bytes.size()))) {
        return Result<bool>::failure(
            "Failed to write " + std::string(label) + " file: " + path.string());
    }

    file.flush();
    if (!file) {
        return Result<bool>::failure(
            "Failed to flush " + std::string(label) + " file: " + path.string());
    }
    return Result<bool>::success(true);
}

}  // namespace smashset::detail
