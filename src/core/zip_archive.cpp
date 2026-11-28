#include "core/zip_archive.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>

#include "core/binary_io.hpp"

namespace smashset {

namespace {

constexpr std::uint32_t kZipLocalHeaderSig = 0x04034B50U;
constexpr std::uint32_t kZipCentralHeaderSig = 0x02014B50U;
constexpr std::uint32_t kZipEndOfCentralDirSig = 0x06054B50U;
constexpr std::uint16_t kZipMethodStore = 0U;
constexpr std::uint16_t kZipMethodDeflate = 8U;
constexpr std::size_t kEocdFixedSize = 22U;
constexpr std::size_t kMaxZipComment = 65535U;
constexpr std::size_t kLocalHeaderFixedSize = 30U;
constexpr std::size_t kCentralHeaderFixedSize = 46U;

[[nodiscard]] std::uint16_t read_le_u16_span(std::span<const std::uint8_t> data,
                                             std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(data[offset]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[offset + 1U]) << 8U);
}

[[nodiscard]] std::uint32_t read_le_u32_span(std::span<const std::uint8_t> data,
                                             std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(data[offset]) |
           (static_cast<std::uint32_t>(data[offset + 1U]) << 8U) |
           (static_cast<std::uint32_t>(data[offset + 2U]) << 16U) |
           (static_cast<std::uint32_t>(data[offset + 3U]) << 24U);
}

[[nodiscard]] char ascii_tolower(char c) noexcept {
    const auto uc = static_cast<unsigned char>(c);
    if (uc >= 'A' && uc <= 'Z') {
        return static_cast<char>(uc + ('a' - 'A'));
    }
    return c;
}

[[nodiscard]] std::optional<std::string> normalize_zip_rel_path(std::string_view raw,
                                                                bool preserve_case) {
    std::string out;
    out.reserve(raw.size());

    std::size_t pos = 0;
    while (pos < raw.size()) {
        while (pos < raw.size() && (raw[pos] == '/' || raw[pos] == '\\')) {
            ++pos;
        }
        if (pos >= raw.size()) {
            break;
        }
        std::size_t end = pos;
        while (end < raw.size() && raw[end] != '/' && raw[end] != '\\') {
            ++end;
        }
        const std::string_view segment = raw.substr(pos, end - pos);
        pos = end;

        if (segment.empty() || segment == ".") {
            continue;
        }
        if (segment == "..") {
            return std::nullopt;
        }
        if (!out.empty()) {
            out.push_back('/');
        }
        for (const char ch : segment) {
            out.push_back(preserve_case ? ch : ascii_tolower(ch));
        }
    }

    if (out.empty()) {
        return std::nullopt;
    }
    return out;
}

[[nodiscard]] constexpr std::array<std::uint32_t, 256> make_crc32_table() noexcept {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256U; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k) {
            c = ((c & 1U) != 0U) ? (0xEDB88320U ^ (c >> 1U)) : (c >> 1U);
        }
        table[i] = c;
    }
    return table;
}

constexpr auto kCrc32Table = make_crc32_table();

class LsbBitReader {
public:
    explicit LsbBitReader(std::span<const std::uint8_t> data) noexcept : data_(data) {}

    [[nodiscard]] bool read_bit(std::uint32_t& out_bit) noexcept {
        if (bit_count_ == 0U) {
            if (byte_pos_ >= data_.size()) {
                return false;
            }
            bit_buf_ = data_[byte_pos_++];
            bit_count_ = 8U;
        }
        out_bit = bit_buf_ & 1U;
        bit_buf_ >>= 1U;
        --bit_count_;
        return true;
    }

    [[nodiscard]] bool read_bits(std::uint32_t count, std::uint32_t& out) noexcept {
        out = 0U;
        for (std::uint32_t i = 0; i < count; ++i) {
            std::uint32_t bit = 0U;
            if (!read_bit(bit)) {
                return false;
            }
            out |= (bit << i);
        }
        return true;
    }

    void align_to_byte() noexcept {
        bit_buf_ = 0U;
        bit_count_ = 0U;
    }

    [[nodiscard]] bool read_u16_aligned(std::uint16_t& out) noexcept {
        if (bit_count_ != 0U || byte_pos_ + 2U > data_.size()) {
            return false;
        }
        out = read_le_u16_span(data_, byte_pos_);
        byte_pos_ += 2U;
        return true;
    }

    [[nodiscard]] bool copy_bytes_aligned(std::size_t count, std::vector<std::uint8_t>& out) {
        if (bit_count_ != 0U || byte_pos_ + count > data_.size()) {
            return false;
        }
        out.insert(out.end(),
                   data_.begin() + static_cast<std::ptrdiff_t>(byte_pos_),
                   data_.begin() + static_cast<std::ptrdiff_t>(byte_pos_ + count));
        byte_pos_ += count;
        return true;
    }

private:
    std::span<const std::uint8_t> data_;
    std::size_t byte_pos_ = 0U;
    std::uint32_t bit_buf_ = 0U;
    std::uint32_t bit_count_ = 0U;
};

struct CanonicalHuffman {
    static constexpr std::size_t kMaxBits = 15U;

    std::array<std::int32_t, kMaxBits + 1U> counts{};
    std::vector<std::uint16_t> symbols;

    [[nodiscard]] bool build(std::span<const std::uint8_t> lengths) {
        counts.fill(0);
        for (const std::uint8_t len : lengths) {
            if (len > kMaxBits) {
                return false;
            }
            ++counts[len];
        }
        counts[0] = 0;

        // Verify Kraft inequality does not oversubscribe the canonical tree.
        std::int32_t left = 1;
        for (std::size_t bits = 1U; bits <= kMaxBits; ++bits) {
            left <<= 1;
            left -= counts[bits];
            if (left < 0) {
                return false;
            }
        }

        std::array<std::int32_t, kMaxBits + 1U> offsets{};
        for (std::size_t bits = 1U; bits < kMaxBits; ++bits) {
            offsets[bits + 1U] = offsets[bits] + counts[bits];
        }

        symbols.assign(lengths.size(), 0U);
        for (std::size_t sym = 0; sym < lengths.size(); ++sym) {
            const std::uint8_t len = lengths[sym];
            if (len != 0U) {
                const auto idx = static_cast<std::size_t>(offsets[len]++);
                if (idx >= symbols.size()) {
                    return false;
                }
                symbols[idx] = static_cast<std::uint16_t>(sym);
            }
        }
        return true;
    }

    [[nodiscard]] bool decode(LsbBitReader& reader, std::uint16_t& out_sym) const noexcept {
        std::int32_t code = 0;
        std::int32_t first = 0;
        std::int32_t index = 0;

        for (std::size_t len = 1U; len <= kMaxBits; ++len) {
            std::uint32_t bit = 0U;
            if (!reader.read_bit(bit)) {
                return false;
            }
            code |= static_cast<std::int32_t>(bit);
            const std::int32_t count = counts[len];
            if (code - count < first) {
                const auto sym_idx = static_cast<std::size_t>(index + (code - first));
                if (sym_idx >= symbols.size()) {
                    return false;
                }
                out_sym = symbols[sym_idx];
                return true;
            }
            index += count;
            first += count;
            first <<= 1;
            code <<= 1;
        }
        return false;
    }
};

[[nodiscard]] const CanonicalHuffman& fixed_litlen_tree() {
    static const CanonicalHuffman tree = []() {
        std::array<std::uint8_t, 288U> lengths{};
        for (std::size_t i = 0U; i <= 143U; ++i) {
            lengths[i] = 8U;
        }
        for (std::size_t i = 144U; i <= 255U; ++i) {
            lengths[i] = 9U;
        }
        for (std::size_t i = 256U; i <= 279U; ++i) {
            lengths[i] = 7U;
        }
        for (std::size_t i = 280U; i <= 287U; ++i) {
            lengths[i] = 8U;
        }
        CanonicalHuffman h;
        (void)h.build(lengths);
        return h;
    }();
    return tree;
}

[[nodiscard]] const CanonicalHuffman& fixed_dist_tree() {
    static const CanonicalHuffman tree = []() {
        std::array<std::uint8_t, 32U> lengths{};
        lengths.fill(5U);
        CanonicalHuffman h;
        (void)h.build(lengths);
        return h;
    }();
    return tree;
}

[[nodiscard]] bool build_dynamic_trees(LsbBitReader& reader,
                                       CanonicalHuffman& out_litlen,
                                       CanonicalHuffman& out_dist) {
    std::uint32_t hlit_raw = 0U;
    std::uint32_t hdist_raw = 0U;
    std::uint32_t hclen_raw = 0U;
    if (!reader.read_bits(5U, hlit_raw) || !reader.read_bits(5U, hdist_raw) ||
        !reader.read_bits(4U, hclen_raw)) {
        return false;
    }

    const std::size_t nlit = static_cast<std::size_t>(hlit_raw) + 257U;
    const std::size_t ndist = static_cast<std::size_t>(hdist_raw) + 1U;
    const std::size_t ncode = static_cast<std::size_t>(hclen_raw) + 4U;
    if (nlit > 286U || ndist > 32U || ncode > 19U) {
        return false;
    }

    constexpr std::array<std::uint8_t, 19U> kCodeOrder{{
        16U, 17U, 18U, 0U, 8U, 7U, 9U, 6U, 10U, 5U, 11U, 4U, 12U, 3U, 13U, 2U, 14U, 1U, 15U,
    }};

    std::array<std::uint8_t, 19U> code_lengths{};
    for (std::size_t i = 0U; i < ncode; ++i) {
        std::uint32_t len = 0U;
        if (!reader.read_bits(3U, len)) {
            return false;
        }
        code_lengths[kCodeOrder[i]] = static_cast<std::uint8_t>(len);
    }

    CanonicalHuffman code_tree;
    if (!code_tree.build(code_lengths)) {
        return false;
    }

    std::vector<std::uint8_t> combined(nlit + ndist, 0U);
    std::size_t idx = 0U;
    while (idx < combined.size()) {
        std::uint16_t sym = 0U;
        if (!code_tree.decode(reader, sym)) {
            return false;
        }
        if (sym < 16U) {
            combined[idx++] = static_cast<std::uint8_t>(sym);
            continue;
        }

        std::uint8_t repeat_val = 0U;
        std::uint32_t repeat_count = 0U;
        std::uint32_t extra = 0U;
        if (sym == 16U) {
            if (idx == 0U || !reader.read_bits(2U, extra)) {
                return false;
            }
            repeat_val = combined[idx - 1U];
            repeat_count = 3U + extra;
        } else if (sym == 17U) {
            if (!reader.read_bits(3U, extra)) {
                return false;
            }
            repeat_count = 3U + extra;
        } else if (sym == 18U) {
            if (!reader.read_bits(7U, extra)) {
                return false;
            }
            repeat_count = 11U + extra;
        } else {
            return false;
        }

        if (idx + repeat_count > combined.size()) {
            return false;
        }
        for (std::uint32_t k = 0U; k < repeat_count; ++k) {
            combined[idx++] = repeat_val;
        }
    }

    const auto span = std::span<const std::uint8_t>(combined);
    return out_litlen.build(span.subspan(0U, nlit)) && out_dist.build(span.subspan(nlit, ndist));
}

[[nodiscard]] Result<std::vector<std::uint8_t>> inflate_deflate(
    std::span<const std::uint8_t> compressed,
    std::uint32_t expected_uncompressed_size) {
    constexpr std::array<std::uint16_t, 29U> kLenBase{{
        3U,  4U,  5U,  6U,  7U,  8U,  9U,  10U, 11U, 13U, 15U, 17U, 19U, 23U, 27U,
        31U, 35U, 43U, 51U, 59U, 67U, 83U, 99U, 115U, 131U, 163U, 195U, 227U, 258U,
    }};
    constexpr std::array<std::uint8_t, 29U> kLenExtra{{
        0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 1U, 1U, 1U, 1U, 2U, 2U, 2U,
        2U, 3U, 3U, 3U, 3U, 4U, 4U, 4U, 4U, 5U, 5U, 5U, 5U, 0U,
    }};
    constexpr std::array<std::uint16_t, 30U> kDistBase{{
        1U,    2U,    3U,    4U,    5U,     7U,     9U,     13U,    17U,    25U,
        33U,   49U,   65U,   97U,   129U,   193U,   257U,   385U,   513U,   769U,
        1025U, 1537U, 2049U, 3073U, 4097U,  6145U,  8193U,  12289U, 16385U, 24577U,
    }};
    constexpr std::array<std::uint8_t, 30U> kDistExtra{{
        0U, 0U, 0U, 0U, 1U, 1U, 2U,  2U,  3U,  3U,  4U,  4U,  5U,  5U,  6U,
        6U, 7U, 7U, 8U, 8U, 9U, 9U, 10U, 10U, 11U, 11U, 12U, 12U, 13U, 13U,
    }};

    std::vector<std::uint8_t> out;
    out.reserve(expected_uncompressed_size);

    LsbBitReader reader(compressed);
    bool final_block = false;

    while (!final_block) {
        std::uint32_t bfinal = 0U;
        std::uint32_t btype = 0U;
        if (!reader.read_bit(bfinal) || !reader.read_bits(2U, btype)) {
            return Result<std::vector<std::uint8_t>>::failure(
                "Truncated Deflate block header.");
        }
        final_block = (bfinal != 0U);

        if (btype == 0U) {
            reader.align_to_byte();
            std::uint16_t len = 0U;
            std::uint16_t nlen = 0U;
            if (!reader.read_u16_aligned(len) || !reader.read_u16_aligned(nlen) ||
                static_cast<std::uint16_t>(len ^ nlen) != 0xFFFFU) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Corrupt uncompressed Deflate block header.");
            }
            if (out.size() + len > expected_uncompressed_size) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Deflate stored block exceeds expected uncompressed size.");
            }
            if (!reader.copy_bytes_aligned(len, out)) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Truncated Deflate stored block payload.");
            }
            continue;
        }

        if (btype == 3U) {
            return Result<std::vector<std::uint8_t>>::failure(
                "Unsupported Deflate reserved block type.");
        }

        CanonicalHuffman dyn_litlen;
        CanonicalHuffman dyn_dist;
        const CanonicalHuffman* litlen = &fixed_litlen_tree();
        const CanonicalHuffman* dist = &fixed_dist_tree();
        if (btype == 2U) {
            if (!build_dynamic_trees(reader, dyn_litlen, dyn_dist)) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Invalid dynamic Huffman table in Deflate stream.");
            }
            litlen = &dyn_litlen;
            dist = &dyn_dist;
        }

        while (true) {
            std::uint16_t sym = 0U;
            if (!litlen->decode(reader, sym)) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Failed decoding Deflate literal/length symbol.");
            }
            if (sym < 256U) {
                if (out.size() >= expected_uncompressed_size) {
                    return Result<std::vector<std::uint8_t>>::failure(
                        "Deflate stream exceeded declared uncompressed size.");
                }
                out.push_back(static_cast<std::uint8_t>(sym));
                continue;
            }
            if (sym == 256U) {
                break;
            }
            if (sym > 285U) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Invalid Deflate length symbol.");
            }

            const std::size_t len_idx = static_cast<std::size_t>(sym - 257U);
            std::uint32_t len_extra = 0U;
            if (kLenExtra[len_idx] > 0U && !reader.read_bits(kLenExtra[len_idx], len_extra)) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Truncated Deflate match length extra bits.");
            }
            const std::uint32_t match_len = kLenBase[len_idx] + len_extra;

            std::uint16_t dist_sym = 0U;
            if (!dist->decode(reader, dist_sym) || dist_sym >= kDistBase.size()) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Invalid Deflate distance symbol.");
            }
            std::uint32_t dist_extra = 0U;
            if (kDistExtra[dist_sym] > 0U &&
                !reader.read_bits(kDistExtra[dist_sym], dist_extra)) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Truncated Deflate match distance extra bits.");
            }
            const std::uint32_t match_dist = kDistBase[dist_sym] + dist_extra;

            if (match_dist == 0U || match_dist > out.size()) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Invalid Deflate back-reference distance.");
            }
            if (out.size() + match_len > expected_uncompressed_size) {
                return Result<std::vector<std::uint8_t>>::failure(
                    "Deflate back-reference exceeded declared uncompressed size.");
            }

            for (std::uint32_t k = 0U; k < match_len; ++k) {
                out.push_back(out[out.size() - match_dist]);
            }
        }
    }

    if (out.size() != expected_uncompressed_size) {
        return Result<std::vector<std::uint8_t>>::failure(
            "Deflate output size mismatch.");
    }
    return Result<std::vector<std::uint8_t>>::success(std::move(out));
}

[[nodiscard]] std::string detect_root_prefix(const std::vector<ZipEntryInfo>& entries) {
    for (const auto& entry : entries) {
        if (entry.normalized_path.rfind("data/bmp/", 0U) == 0U) {
            return {};
        }
    }

    std::string best;
    for (const auto& entry : entries) {
        const std::size_t pos = entry.normalized_path.find("/data/bmp/");
        if (pos != std::string::npos) {
            const std::string candidate = entry.normalized_path.substr(0U, pos + 1U);
            if (best.empty() || candidate.size() < best.size()) {
                best = candidate;
            }
        }
    }
    return best;
}

}  // namespace

std::uint32_t ZipArchive::crc32(std::span<const std::uint8_t> data) noexcept {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (const std::uint8_t byte : data) {
        crc = kCrc32Table[(crc ^ byte) & 0xFFU] ^ (crc >> 8U);
    }
    return crc ^ 0xFFFFFFFFU;
}

Result<ZipArchive> ZipArchive::parse_index(std::vector<std::uint8_t> owned,
                                           std::span<const std::uint8_t> borrowed) {
    ZipArchive archive;
    archive.owned_bytes_ = std::move(owned);
    archive.borrowed_bytes_ = borrowed;
    const std::span<const std::uint8_t> data = archive.raw_bytes();

    if (data.size() < kEocdFixedSize) {
        return Result<ZipArchive>::failure("Input too small to be a valid ZIP archive.");
    }

    const std::size_t min_offset =
        data.size() > (kEocdFixedSize + kMaxZipComment)
            ? (data.size() - kEocdFixedSize - kMaxZipComment)
            : 0U;
    std::optional<std::size_t> eocd_offset;
    for (std::size_t pos = data.size() - kEocdFixedSize;; --pos) {
        if (read_le_u32_span(data, pos) == kZipEndOfCentralDirSig) {
            const std::uint16_t comment_len = read_le_u16_span(data, pos + 20U);
            if (pos + kEocdFixedSize + comment_len == data.size()) {
                eocd_offset = pos;
                break;
            }
        }
        if (pos == min_offset) {
            break;
        }
    }

    if (!eocd_offset.has_value()) {
        return Result<ZipArchive>::failure(
            "ZIP End of Central Directory record not found.");
    }

    const std::uint16_t disk_num = read_le_u16_span(data, *eocd_offset + 4U);
    const std::uint16_t cd_disk = read_le_u16_span(data, *eocd_offset + 6U);
    const std::uint16_t entries_disk = read_le_u16_span(data, *eocd_offset + 8U);
    const std::uint16_t entries_total = read_le_u16_span(data, *eocd_offset + 10U);
    const std::uint32_t cd_size = read_le_u32_span(data, *eocd_offset + 12U);
    const std::uint32_t cd_offset = read_le_u32_span(data, *eocd_offset + 16U);

    if (disk_num != 0U || cd_disk != 0U || entries_disk != entries_total) {
        return Result<ZipArchive>::failure("Multi-disk ZIP archives are not supported.");
    }
    if (entries_total == 0xFFFFU || cd_size == 0xFFFFFFFFU || cd_offset == 0xFFFFFFFFU) {
        return Result<ZipArchive>::failure("ZIP64 archives are not supported.");
    }
    if (static_cast<std::size_t>(cd_offset) + cd_size > *eocd_offset) {
        return Result<ZipArchive>::failure("ZIP central directory extends past EOCD.");
    }

    std::size_t cursor = cd_offset;
    const std::size_t cd_end = static_cast<std::size_t>(cd_offset) + cd_size;
    archive.entries_.reserve(entries_total);

    for (std::uint16_t idx = 0U; idx < entries_total; ++idx) {
        if (cursor + kCentralHeaderFixedSize > cd_end) {
            return Result<ZipArchive>::failure("Truncated ZIP central directory header.");
        }
        if (read_le_u32_span(data, cursor) != kZipCentralHeaderSig) {
            return Result<ZipArchive>::failure("Invalid ZIP central directory signature.");
        }

        const std::uint16_t flags = read_le_u16_span(data, cursor + 8U);
        const std::uint16_t method = read_le_u16_span(data, cursor + 10U);
        const std::uint32_t crc = read_le_u32_span(data, cursor + 16U);
        const std::uint32_t comp_size = read_le_u32_span(data, cursor + 20U);
        const std::uint32_t uncomp_size = read_le_u32_span(data, cursor + 24U);
        const std::uint16_t name_len = read_le_u16_span(data, cursor + 28U);
        const std::uint16_t extra_len = read_le_u16_span(data, cursor + 30U);
        const std::uint16_t comment_len = read_le_u16_span(data, cursor + 32U);
        const std::uint32_t local_offset = read_le_u32_span(data, cursor + 42U);

        const std::size_t record_len =
            kCentralHeaderFixedSize + name_len + extra_len + comment_len;
        if (cursor + record_len > cd_end) {
            return Result<ZipArchive>::failure("ZIP central directory entry truncated.");
        }

        const std::string_view raw_name(
            reinterpret_cast<const char*>(data.data() + cursor + kCentralHeaderFixedSize),
            name_len);
        cursor += record_len;

        const bool is_dir = !raw_name.empty() &&
                            (raw_name.back() == '/' || raw_name.back() == '\\');
        const bool is_encrypted = (flags & 0x0001U) != 0U;
        if (is_dir || is_encrypted) {
            continue;
        }
        if (comp_size == 0xFFFFFFFFU || uncomp_size == 0xFFFFFFFFU ||
            local_offset == 0xFFFFFFFFU) {
            return Result<ZipArchive>::failure("ZIP64 entry headers are not supported.");
        }

        const auto normalized = normalize_zip_rel_path(raw_name, false);
        if (!normalized.has_value()) {
            continue;
        }

        archive.entries_.push_back(ZipEntryInfo{
            *normalized,
            method,
            crc,
            comp_size,
            uncomp_size,
            local_offset,
        });
    }

    std::sort(archive.entries_.begin(),
              archive.entries_.end(),
              [](const ZipEntryInfo& a, const ZipEntryInfo& b) {
                  return a.normalized_path < b.normalized_path;
              });
    archive.root_prefix_ = detect_root_prefix(archive.entries_);
    return Result<ZipArchive>::success(std::move(archive));
}

Result<ZipArchive> ZipArchive::open(std::vector<std::uint8_t> archive_bytes) {
    return parse_index(std::move(archive_bytes), {});
}

Result<ZipArchive> ZipArchive::open_view(std::span<const std::uint8_t> borrowed_bytes) {
    return parse_index({}, borrowed_bytes);
}

Result<ZipArchive> ZipArchive::open_file(const std::filesystem::path& zip_path) {
    auto bytes = detail::read_binary_file(zip_path, "zip archive");
    if (!bytes.ok()) {
        return Result<ZipArchive>::failure(bytes.error());
    }
    return parse_index(std::move(bytes.value()), {});
}

const ZipEntryInfo* ZipArchive::find_entry(std::string_view relative_path) const noexcept {
    const auto normalized = normalize_zip_rel_path(relative_path, false);
    if (!normalized.has_value()) {
        return nullptr;
    }

    const auto lookup = [this](const std::string& key) -> const ZipEntryInfo* {
        const auto it = std::lower_bound(
            entries_.begin(),
            entries_.end(),
            key,
            [](const ZipEntryInfo& entry, const std::string& target) {
                return entry.normalized_path < target;
            });
        if (it != entries_.end() && it->normalized_path == key) {
            return &(*it);
        }
        return nullptr;
    };

    if (const ZipEntryInfo* exact = lookup(*normalized); exact != nullptr) {
        return exact;
    }
    if (!root_prefix_.empty()) {
        return lookup(root_prefix_ + *normalized);
    }
    return nullptr;
}

bool ZipArchive::exists(std::string_view relative_path) const noexcept {
    return find_entry(relative_path) != nullptr;
}

std::vector<std::string> ZipArchive::list_entries(std::string_view prefix) const {
    auto normalized = normalize_zip_rel_path(prefix, false);
    std::string needle = normalized.has_value() ? *normalized : std::string{};
    if (!needle.empty() && needle.back() != '/') {
        needle.push_back('/');
    }

    std::vector<std::string> out;
    const auto collect = [&](const std::string& effective_prefix, std::size_t strip_len) {
        for (const auto& entry : entries_) {
            if (effective_prefix.empty() ||
                entry.normalized_path.rfind(effective_prefix, 0U) == 0U) {
                if (strip_len <= entry.normalized_path.size()) {
                    out.push_back(entry.normalized_path.substr(strip_len));
                }
            }
        }
    };

    if (!root_prefix_.empty()) {
        collect(root_prefix_ + needle, root_prefix_.size());
    }
    if (out.empty()) {
        collect(needle, 0U);
    }
    return out;
}

Result<std::vector<std::uint8_t>> ZipArchive::extract_entry(
    std::string_view relative_path) const {
    const ZipEntryInfo* entry = find_entry(relative_path);
    if (entry == nullptr) {
        return Result<std::vector<std::uint8_t>>::failure(
            "ZIP entry not found: " + std::string(relative_path));
    }

    const std::span<const std::uint8_t> data = raw_bytes();
    const std::size_t local_off = entry->local_header_offset;
    if (local_off + kLocalHeaderFixedSize > data.size()) {
        return Result<std::vector<std::uint8_t>>::failure(
            "ZIP local header extends past end of archive.");
    }
    if (read_le_u32_span(data, local_off) != kZipLocalHeaderSig) {
        return Result<std::vector<std::uint8_t>>::failure(
            "Invalid ZIP local file header signature.");
    }

    const std::uint16_t local_name_len = read_le_u16_span(data, local_off + 26U);
    const std::uint16_t local_extra_len = read_le_u16_span(data, local_off + 28U);
    const std::size_t payload_off =
        local_off + kLocalHeaderFixedSize + local_name_len + local_extra_len;
    if (payload_off + entry->compressed_size > data.size()) {
        return Result<std::vector<std::uint8_t>>::failure(
            "ZIP compressed entry payload extends past end of archive.");
    }

    const std::span<const std::uint8_t> payload =
        data.subspan(payload_off, entry->compressed_size);

    std::vector<std::uint8_t> out;
    if (entry->compression_method == kZipMethodStore) {
        if (entry->compressed_size != entry->uncompressed_size) {
            return Result<std::vector<std::uint8_t>>::failure(
                "Stored ZIP entry size mismatch.");
        }
        out.assign(payload.begin(), payload.end());
    } else if (entry->compression_method == kZipMethodDeflate) {
        auto inflated = inflate_deflate(payload, entry->uncompressed_size);
        if (!inflated.ok()) {
            return inflated;
        }
        out = std::move(inflated.value());
    } else {
        return Result<std::vector<std::uint8_t>>::failure(
            "Unsupported ZIP compression method (" +
            std::to_string(entry->compression_method) + ") for entry: " + entry->normalized_path);
    }

    if (crc32(out) != entry->crc32) {
        return Result<std::vector<std::uint8_t>>::failure(
            "ZIP CRC-32 mismatch for entry: " + entry->normalized_path);
    }
    return Result<std::vector<std::uint8_t>>::success(std::move(out));
}

Result<std::vector<std::uint8_t>> inflate_raw_deflate(
    std::span<const std::uint8_t> compressed,
    std::size_t expected_uncompressed_size) {
    if (expected_uncompressed_size > std::numeric_limits<std::uint32_t>::max()) {
        return Result<std::vector<std::uint8_t>>::failure(
            "Deflate uncompressed size exceeds 32-bit bound.");
    }
    return inflate_deflate(compressed, static_cast<std::uint32_t>(expected_uncompressed_size));
}

}  // namespace smashset
