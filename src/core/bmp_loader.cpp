#include "core/bmp_loader.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <string>

namespace smashset {

namespace {

constexpr std::size_t kFileHeaderSize = 14;
constexpr std::uint32_t kMinDibHeaderSize = 40;
constexpr std::uint32_t kCompressionRgb = 0;
constexpr std::int32_t kMaxDimension = 16384;

[[nodiscard]] std::uint16_t read_u16_le(std::span<const std::uint8_t> data, std::size_t offset) {
    return static_cast<std::uint16_t>(data[offset]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[offset + 1]) << 8U);
}

[[nodiscard]] std::uint32_t read_u32_le(std::span<const std::uint8_t> data, std::size_t offset) {
    return static_cast<std::uint32_t>(data[offset]) |
           (static_cast<std::uint32_t>(data[offset + 1]) << 8U) |
           (static_cast<std::uint32_t>(data[offset + 2]) << 16U) |
           (static_cast<std::uint32_t>(data[offset + 3]) << 24U);
}

[[nodiscard]] std::int32_t read_i32_le(std::span<const std::uint8_t> data, std::size_t offset) {
    const std::uint32_t raw = read_u32_le(data, offset);
    return static_cast<std::int32_t>(raw);
}

[[nodiscard]] std::uint8_t extract_pixel_index(std::span<const std::uint8_t> row,
                                               std::int32_t x,
                                               std::uint16_t bpp) {
    const std::size_t ux = static_cast<std::size_t>(x);
    if (bpp == 1) {
        const std::uint8_t byte_val = row[ux / 8U];
        const std::uint8_t bit_shift = static_cast<std::uint8_t>(7U - (ux % 8U));
        return static_cast<std::uint8_t>((byte_val >> bit_shift) & 0x01U);
    }
    if (bpp == 4) {
        const std::uint8_t byte_val = row[ux / 2U];
        if ((ux % 2U) == 0U) {
            return static_cast<std::uint8_t>((byte_val >> 4U) & 0x0FU);
        }
        return static_cast<std::uint8_t>(byte_val & 0x0FU);
    }
    return row[ux];
}

}  // namespace

Result<BmpImage> load_bmp_from_bytes(std::span<const std::uint8_t> data) {
    if (data.size() < kFileHeaderSize + kMinDibHeaderSize) {
        return Result<BmpImage>::failure("BMP data too small for headers.");
    }

    if (data[0] != 'B' || data[1] != 'M') {
        return Result<BmpImage>::failure("Invalid BMP signature.");
    }

    const std::uint32_t pixel_data_offset = read_u32_le(data, 10);
    const std::uint32_t dib_size = read_u32_le(data, 14);
    if (dib_size < kMinDibHeaderSize) {
        return Result<BmpImage>::failure("Unsupported BMP DIB header size.");
    }
    if (kFileHeaderSize + static_cast<std::size_t>(dib_size) > data.size()) {
        return Result<BmpImage>::failure("BMP DIB header extends past end of file.");
    }

    const std::int32_t raw_width = read_i32_le(data, 18);
    const std::int32_t raw_height = read_i32_le(data, 22);
    const std::uint16_t planes = read_u16_le(data, 26);
    const std::uint16_t bpp = read_u16_le(data, 28);
    const std::uint32_t compression = read_u32_le(data, 30);
    const std::uint32_t colors_used = read_u32_le(data, 46);

    if (raw_width <= 0 || raw_width > kMaxDimension) {
        return Result<BmpImage>::failure("Invalid BMP width.");
    }
    if (raw_height == 0 || raw_height == std::numeric_limits<std::int32_t>::min()) {
        return Result<BmpImage>::failure("Invalid BMP height.");
    }
    const bool top_down = raw_height < 0;
    const std::int32_t abs_height = top_down ? -raw_height : raw_height;
    if (abs_height > kMaxDimension) {
        return Result<BmpImage>::failure("BMP height exceeds safe maximum.");
    }

    if (planes != 1) {
        return Result<BmpImage>::failure("Unsupported BMP plane count.");
    }
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24) {
        return Result<BmpImage>::failure("Unsupported BMP bit depth (expected 1, 4, 8, or 24).");
    }
    if (compression != kCompressionRgb) {
        return Result<BmpImage>::failure("Unsupported compressed BMP (expected BI_RGB).");
    }

    const std::size_t palette_offset = kFileHeaderSize + static_cast<std::size_t>(dib_size);
    if (pixel_data_offset < palette_offset || pixel_data_offset > data.size()) {
        return Result<BmpImage>::failure("Invalid BMP pixel data offset.");
    }

    BmpImage image;
    image.width = raw_width;
    image.height = abs_height;
    image.bpp = bpp;

    if (bpp <= 8) {
        const std::uint32_t max_entries = 1U << bpp;
        const std::uint32_t declared_entries = (colors_used != 0U) ? colors_used : max_entries;
        const std::size_t available_palette_bytes = pixel_data_offset - palette_offset;
        const std::size_t needed_palette_bytes = static_cast<std::size_t>(declared_entries) * 4U;

        if (needed_palette_bytes > available_palette_bytes) {
            return Result<BmpImage>::failure("BMP palette exceeds header-to-pixel gap.");
        }

        image.palette.reserve(declared_entries);
        for (std::uint32_t i = 0; i < declared_entries; ++i) {
            const std::size_t entry_off = palette_offset + static_cast<std::size_t>(i) * 4U;
            // Windows BMP palettes store channels in BGRA order; alpha byte is ignored for BI_RGB.
            image.palette.push_back(Color32{
                data[entry_off + 2U],
                data[entry_off + 1U],
                data[entry_off + 0U],
                255U,
            });
        }
    }

    const std::uint64_t row_bits = static_cast<std::uint64_t>(raw_width) * bpp;
    const std::uint64_t row_stride = ((row_bits + 31ULL) / 32ULL) * 4ULL;
    const std::uint64_t required_pixel_bytes =
        row_stride * static_cast<std::uint64_t>(abs_height);

    if (static_cast<std::uint64_t>(pixel_data_offset) + required_pixel_bytes > data.size()) {
        return Result<BmpImage>::failure("BMP pixel data is truncated.");
    }

    const std::size_t pixel_count =
        static_cast<std::size_t>(raw_width) * static_cast<std::size_t>(abs_height);
    image.pixels.resize(pixel_count);
    if (bpp <= 8) {
        image.indices.resize(pixel_count);
    }

    for (std::int32_t file_row = 0; file_row < abs_height; ++file_row) {
        const std::int32_t dst_y = top_down ? file_row : (abs_height - 1 - file_row);
        const std::size_t row_off =
            static_cast<std::size_t>(pixel_data_offset) +
            static_cast<std::size_t>(file_row) * static_cast<std::size_t>(row_stride);
        const std::span<const std::uint8_t> row_span =
            data.subspan(row_off, static_cast<std::size_t>(row_stride));
        const std::size_t dst_row_start =
            static_cast<std::size_t>(dst_y) * static_cast<std::size_t>(raw_width);

        if (bpp <= 8) {
            for (std::int32_t x = 0; x < raw_width; ++x) {
                const std::uint8_t idx = extract_pixel_index(row_span, x, bpp);
                if (idx >= image.palette.size()) {
                    return Result<BmpImage>::failure("BMP pixel index exceeds palette size.");
                }
                const std::size_t dst_pos = dst_row_start + static_cast<std::size_t>(x);
                image.indices[dst_pos] = idx;
                image.pixels[dst_pos] = image.palette[idx];
            }
        } else {
            for (std::int32_t x = 0; x < raw_width; ++x) {
                const std::size_t byte_off = static_cast<std::size_t>(x) * 3U;
                const std::size_t dst_pos = dst_row_start + static_cast<std::size_t>(x);
                image.pixels[dst_pos] = Color32{
                    row_span[byte_off + 2U],
                    row_span[byte_off + 1U],
                    row_span[byte_off + 0U],
                    255U,
                };
            }
        }
    }

    return Result<BmpImage>::success(std::move(image));
}

Result<BmpImage> load_bmp_from_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return Result<BmpImage>::failure("Failed to open BMP file: " + path.string());
    }

    const std::ifstream::pos_type file_size = file.tellg();
    if (file_size < 0) {
        return Result<BmpImage>::failure("Failed to determine BMP file size: " + path.string());
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(file_size));
    file.seekg(0, std::ios::beg);
    if (!bytes.empty() &&
        !file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
        return Result<BmpImage>::failure("Failed to read BMP file: " + path.string());
    }

    return load_bmp_from_bytes(bytes);
}

}  // namespace smashset
