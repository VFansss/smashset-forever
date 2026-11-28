#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "core/asset_source.hpp"
#include "core/build_info.hpp"
#include "core/engine.hpp"
#include "core/game_data.hpp"
#include "core/palette_config.hpp"
#include "core/private_bundle.hpp"
#include "core/zip_archive.hpp"
#include "test_harness.hpp"

namespace {

struct TempDirGuard {
    std::filesystem::path path;

    explicit TempDirGuard(std::filesystem::path p) : path(std::move(p)) {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        std::filesystem::create_directories(path, ec);
    }

    ~TempDirGuard() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

void append_le_u16(std::vector<std::uint8_t>& dst, std::uint16_t v) {
    dst.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    dst.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
}

void append_le_u32(std::vector<std::uint8_t>& dst, std::uint32_t v) {
    dst.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    dst.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    dst.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    dst.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

struct ZipBuildEntry {
    std::string name;
    std::vector<std::uint8_t> uncompressed;
    std::vector<std::uint8_t> compressed;
    std::uint16_t method = 0;
    std::uint32_t crc_override = 0;
    bool override_crc = false;
};

[[nodiscard]] std::vector<std::uint8_t> build_synthetic_zip(
    const std::vector<ZipBuildEntry>& entries) {
    struct Placed {
        std::uint32_t offset = 0;
        std::uint32_t crc = 0;
        std::uint32_t comp_size = 0;
        std::uint32_t uncomp_size = 0;
        std::uint16_t method = 0;
        std::string name;
    };

    std::vector<std::uint8_t> archive;
    std::vector<Placed> placed;

    for (const auto& entry : entries) {
        const auto& payload = entry.method == 0 ? entry.uncompressed : entry.compressed;
        const std::uint32_t crc =
            entry.override_crc ? entry.crc_override : smashset::ZipArchive::crc32(entry.uncompressed);
        const auto local_offset = static_cast<std::uint32_t>(archive.size());

        // Local file header (30 bytes fixed)
        append_le_u32(archive, 0x04034B50U);
        append_le_u16(archive, 20U);
        append_le_u16(archive, 0U);
        append_le_u16(archive, entry.method);
        append_le_u16(archive, 0U);
        append_le_u16(archive, 0U);
        append_le_u32(archive, crc);
        append_le_u32(archive, static_cast<std::uint32_t>(payload.size()));
        append_le_u32(archive, static_cast<std::uint32_t>(entry.uncompressed.size()));
        append_le_u16(archive, static_cast<std::uint16_t>(entry.name.size()));
        append_le_u16(archive, 0U);
        archive.insert(archive.end(), entry.name.begin(), entry.name.end());
        archive.insert(archive.end(), payload.begin(), payload.end());

        placed.push_back(Placed{
            local_offset,
            crc,
            static_cast<std::uint32_t>(payload.size()),
            static_cast<std::uint32_t>(entry.uncompressed.size()),
            entry.method,
            entry.name,
        });
    }

    const auto cd_offset = static_cast<std::uint32_t>(archive.size());
    for (const auto& item : placed) {
        append_le_u32(archive, 0x02014B50U);
        append_le_u16(archive, 20U);
        append_le_u16(archive, 20U);
        append_le_u16(archive, 0U);
        append_le_u16(archive, item.method);
        append_le_u16(archive, 0U);
        append_le_u16(archive, 0U);
        append_le_u32(archive, item.crc);
        append_le_u32(archive, item.comp_size);
        append_le_u32(archive, item.uncomp_size);
        append_le_u16(archive, static_cast<std::uint16_t>(item.name.size()));
        append_le_u16(archive, 0U);
        append_le_u16(archive, 0U);
        append_le_u16(archive, 0U);
        append_le_u16(archive, 0U);
        append_le_u32(archive, 0U);
        append_le_u32(archive, item.offset);
        archive.insert(archive.end(), item.name.begin(), item.name.end());
    }

    const auto cd_size = static_cast<std::uint32_t>(archive.size() - cd_offset);
    append_le_u32(archive, 0x06054B50U);
    append_le_u16(archive, 0U);
    append_le_u16(archive, 0U);
    append_le_u16(archive, static_cast<std::uint16_t>(placed.size()));
    append_le_u16(archive, static_cast<std::uint16_t>(placed.size()));
    append_le_u32(archive, cd_size);
    append_le_u32(archive, cd_offset);
    append_le_u16(archive, 0U);
    return archive;
}

class LsbBitWriter {
public:
    void write_lsb_bits(std::uint32_t value, std::uint32_t count) {
        for (std::uint32_t i = 0U; i < count; ++i) {
            cur_ |= static_cast<std::uint8_t>(((value >> i) & 1U) << bit_pos_);
            ++bit_pos_;
            if (bit_pos_ == 8U) {
                bytes_.push_back(cur_);
                cur_ = 0U;
                bit_pos_ = 0U;
            }
        }
    }

    void write_msb_bits(std::uint32_t value, std::uint32_t count) {
        for (std::uint32_t i = count; i > 0U; --i) {
            write_lsb_bits((value >> (i - 1U)) & 1U, 1U);
        }
    }

    std::vector<std::uint8_t> finish() {
        if (bit_pos_ > 0U) {
            bytes_.push_back(cur_);
            cur_ = 0U;
            bit_pos_ = 0U;
        }
        return std::move(bytes_);
    }

private:
    std::vector<std::uint8_t> bytes_;
    std::uint8_t cur_ = 0U;
    std::uint32_t bit_pos_ = 0U;
};

[[nodiscard]] std::vector<std::uint8_t> encode_fixed_deflate_abc_rle() {
    // Fixed Huffman block: literals 'A', 'B', 'C', then match (len=6, dist=3) -> "ABCABCABC".
    LsbBitWriter bw;
    bw.write_lsb_bits(1U, 1U);  // BFINAL = 1
    bw.write_lsb_bits(1U, 2U);  // BTYPE = 01 (Fixed Huffman)
    bw.write_msb_bits(0x30U + 'A', 8U);
    bw.write_msb_bits(0x30U + 'B', 8U);
    bw.write_msb_bits(0x30U + 'C', 8U);
    bw.write_msb_bits(260U - 256U, 7U);  // Length symbol 260 => length 6
    bw.write_msb_bits(2U, 5U);           // Distance symbol 2 => distance 3
    bw.write_msb_bits(0U, 7U);           // Symbol 256 => End of block
    return bw.finish();
}

[[nodiscard]] std::vector<std::uint8_t> make_stored_deflate_block(std::string_view text) {
    std::vector<std::uint8_t> stream;
    stream.push_back(0x01U);  // BFINAL=1, BTYPE=00
    const auto len = static_cast<std::uint16_t>(text.size());
    const auto nlen = static_cast<std::uint16_t>(~len);
    append_le_u16(stream, len);
    append_le_u16(stream, nlen);
    stream.insert(stream.end(), text.begin(), text.end());
    return stream;
}

}  // namespace

TEST_CASE("Build info exposes valid asset-free public baseline metadata") {
    CHECK(!smashset::build_info::kAppVersion.empty());
    CHECK(smashset::build_info::kAppLicense == "AGPL-3.0-only");
    CHECK(!smashset::build_info::kPrivateBundleEnabled);
    CHECK(!smashset::is_private_bundle_enabled());
    CHECK(smashset::embedded_private_bundle_bytes().empty());

    CHECK(smashset::build_info::kProjectLinks.size() >= 5U);
    std::size_t download_count = 0U;
    std::size_t donation_count = 0U;
    bool repo_matched = false;
    for (const auto& link : smashset::build_info::kProjectLinks) {
        CHECK(!link.id.empty());
        CHECK(!link.type.empty());
        CHECK(!link.name.empty());
        CHECK(!link.url.empty());
        if (link.type == "download") {
            ++download_count;
        } else if (link.type == "donation") {
            ++donation_count;
        } else if (link.type == "repository" && link.url == smashset::build_info::kRepoUrl) {
            repo_matched = true;
        }
    }
    CHECK(download_count >= 1U);
    CHECK(donation_count >= 1U);
    CHECK(repo_matched);
}

TEST_CASE("ZipArchive verifies CRC-32, Stored and Deflate entries, and wrapper prefix stripping") {
    constexpr std::string_view kCheck = "123456789";
    const auto span = std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(kCheck.data()), kCheck.size());
    CHECK(smashset::ZipArchive::crc32(span) == 0xCBF43926U);

    const std::string_view palette_text = "#NAME:TEST\n#FL_NORMAL:4\n";
    const std::string_view expected_rle = "ABCABCABC";

    ZipBuildEntry stored_entry{
        "SmashSet_v2.3/Data/BMP/Palette",
        std::vector<std::uint8_t>(palette_text.begin(), palette_text.end()),
        {},
        0U,
    };
    ZipBuildEntry deflate_stored_entry{
        "SmashSet_v2.3/Data/Stored.txt",
        std::vector<std::uint8_t>(palette_text.begin(), palette_text.end()),
        make_stored_deflate_block(palette_text),
        8U,
    };
    ZipBuildEntry deflate_rle_entry{
        "SmashSet_v2.3/Data/Rle.txt",
        std::vector<std::uint8_t>(expected_rle.begin(), expected_rle.end()),
        encode_fixed_deflate_abc_rle(),
        8U,
    };
    ZipBuildEntry bad_crc_entry{
        "SmashSet_v2.3/Data/Corrupt.txt",
        {'B', 'A', 'D'},
        {},
        0U,
        0xDEADBEEFU,
        true,
    };

    const auto zip_bytes =
        build_synthetic_zip({stored_entry, deflate_stored_entry, deflate_rle_entry, bad_crc_entry});
    auto opened = smashset::ZipArchive::open(zip_bytes);
    REQUIRE(opened.ok());
    const smashset::ZipArchive& zip = opened.value();
    CHECK(zip.entry_count() == 4U);
    CHECK(zip.detected_root_prefix() == "smashset_v2.3/");

    CHECK(zip.exists("Data/BMP/Palette"));
    CHECK(zip.exists("DATA\\BMP\\PALETTE"));
    CHECK(!zip.exists("../Data/BMP/Palette"));
    CHECK(!zip.exists("Data/BMP/DoesNotExist.bmp"));

    const auto extracted_palette = zip.extract_entry("Data/BMP/Palette");
    REQUIRE(extracted_palette.ok());
    CHECK(std::string(extracted_palette.value().begin(), extracted_palette.value().end()) ==
          palette_text);

    const auto extracted_stored_deflate = zip.extract_entry("Data/Stored.txt");
    REQUIRE(extracted_stored_deflate.ok());
    CHECK(extracted_stored_deflate.value() == deflate_stored_entry.uncompressed);

    const auto extracted_rle = zip.extract_entry("Data/Rle.txt");
    REQUIRE(extracted_rle.ok());
    CHECK(std::string(extracted_rle.value().begin(), extracted_rle.value().end()) ==
          expected_rle);

    const auto corrupt_res = zip.extract_entry("Data/Corrupt.txt");
    CHECK(!corrupt_res.ok());
}

TEST_CASE("ZipAssetSource and Engine keep asset loading unified and saves on disk only") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() / "smashset_forever_vfs_test");
    const std::filesystem::path save_root = tmp.path / "writable_saves";
    std::filesystem::create_directories(save_root / "Save");

    smashset::GameData initial_gd = smashset::default_game_data();
    initial_gd.play_time_frames = 4321;
    REQUIRE(smashset::save_game_data_to_file(save_root / "Save" / "GameData.sav", initial_gd).ok());

    const std::string_view palette_text =
        "#NAME:ZIPSTYLE\n#BK_NORMAL:1\n#FL_NORMAL:4\n#WALL:1\n";
    const auto zip_bytes = build_synthetic_zip({
        ZipBuildEntry{
            "Wrapper/Data/BMP/Palette",
            std::vector<std::uint8_t>(palette_text.begin(), palette_text.end()),
            {},
            0U,
        },
    });
    const std::filesystem::path zip_path = tmp.path / "pack.zip";
    {
        std::ofstream ofs(zip_path, std::ios::binary);
        ofs.write(reinterpret_cast<const char*>(zip_bytes.data()),
                  static_cast<std::streamsize>(zip_bytes.size()));
    }
    CHECK(smashset::is_zip_archive_path(zip_path));

    auto zip_opened = smashset::ZipArchive::open_file(zip_path);
    REQUIRE(zip_opened.ok());
    auto source =
        std::make_unique<smashset::ZipAssetSource>(std::move(zip_opened.value()), zip_path.string());

    smashset::Engine engine;
    engine.init_with_source(std::move(source), save_root);
    CHECK(engine.game_data().play_time_frames == 4321);
    REQUIRE(engine.stage_styles().size() == 1U);
    CHECK(engine.stage_styles()[0].name == "ZIPSTYLE");
    CHECK(!engine.resolve_asset("Data/BMP/Palette").has_value());

    const auto palette_bytes = engine.read_asset_bytes("Data/BMP/Palette");
    REQUIRE(palette_bytes.ok());

    smashset::InputState input;
    engine.tick(input);
    engine.shutdown();

    const auto saved = smashset::load_game_data_from_file(save_root / "Save" / "GameData.sav");
    REQUIRE(saved.ok());
    CHECK(saved.value().play_time_frames == 4322);
}

TEST_CASE("Optional local _original_gamefiles parity through DirectoryAssetSource") {
#ifdef SMASHSET_REPO_ROOT
    const std::filesystem::path orig_dir =
        std::filesystem::path(SMASHSET_REPO_ROOT) / "_original_gamefiles";
    if (!std::filesystem::is_directory(orig_dir / "Data" / "BMP")) {
        return;  // Auto-skip cleanly when local original assets are absent.
    }

    const smashset::DirectoryAssetSource source(orig_dir);
    CHECK(source.exists("Data/BMP/Title.bmp"));
    CHECK(source.resolve_filesystem_path("Data/BMP/Title.bmp").has_value());
    const auto bytes = source.read_bytes("Data/BMP/Palette");
    REQUIRE(bytes.ok());
    const auto parsed = smashset::parse_palette_config(
        std::string_view(reinterpret_cast<const char*>(bytes.value().data()),
                         bytes.value().size()));
    REQUIRE(parsed.ok());
    CHECK(!parsed.value().empty());
#endif
}
