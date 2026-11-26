#include "core/ranking.hpp"

#include <string>

#include "core/binary_io.hpp"

namespace smashset {

namespace {

[[nodiscard]] ModeRanking decode_mode_entry(
    std::span<const std::uint8_t, kRankingEntryByteSize> raw) noexcept {
    ModeRanking out;
    out.version = detail::read_le_i32(raw, 0U);
    out.cleared = (raw[4U] != 0U);
    out.max_stage = detail::read_le_i32(raw, 5U);   // 3 x int32 triple at +0x05; value at [0].
    out.max_score = detail::read_le_i32(raw, 17U);  // 3 x int32 triple at +0x11.
    out.max_speed = detail::read_le_i32(raw, 29U);  // 3 x int32 triple at +0x1D.
    return out;
}

}  // namespace

RankingData default_ranking_data() noexcept {
    return RankingData{};
}

Result<RankingData> parse_ranking_data(std::span<const std::uint8_t> bytes) {
    if (bytes.size() != kRankingByteSize) {
        return Result<RankingData>::failure("Invalid Ranking size (expected 180 bytes, got " +
                                            std::to_string(bytes.size()) + ").");
    }

    RankingData out;
    out.trial =
        decode_mode_entry(bytes.subspan<0U * kRankingEntryByteSize, kRankingEntryByteSize>());
    out.speed =
        decode_mode_entry(bytes.subspan<1U * kRankingEntryByteSize, kRankingEntryByteSize>());
    out.panic =
        decode_mode_entry(bytes.subspan<2U * kRankingEntryByteSize, kRankingEntryByteSize>());
    out.gun = decode_mode_entry(bytes.subspan<3U * kRankingEntryByteSize, kRankingEntryByteSize>());
    return Result<RankingData>::success(out);
}

Result<RankingData> load_ranking_data_from_file(const std::filesystem::path& path) {
    auto bytes = detail::read_binary_file(path, "Ranking");
    if (!bytes.ok()) {
        return Result<RankingData>::failure(bytes.error());
    }
    return parse_ranking_data(bytes.value());
}

}  // namespace smashset
