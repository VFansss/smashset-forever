#include "core/ranking.hpp"

#include <string>

#include "core/binary_io.hpp"

namespace smashset {

namespace {

void insert_top3_descending(std::array<std::int32_t, 3>& slots, std::int32_t value) noexcept {
    if (value == 0) {
        return;
    }
    if (value >= slots[2]) {
        slots[2] = value;
    }
    if (value >= slots[1]) {
        slots[2] = slots[1];
        slots[1] = value;
    }
    if (value >= slots[0]) {
        slots[1] = slots[0];
        slots[0] = value;
    }
}

[[nodiscard]] std::array<std::int32_t, 3> normalized_triple(
    const std::array<std::int32_t, 3>& triple,
    std::int32_t primary_value) noexcept {
    std::array<std::int32_t, 3> out = triple;
    if (out[0] == 0 && primary_value != 0) {
        out[0] = primary_value;
    }
    return out;
}

[[nodiscard]] std::int32_t checksum_term(std::int32_t value) noexcept {
    const std::int32_t rem = value % 511;
    return (rem * rem) % 256;
}

[[nodiscard]] ModeRanking decode_mode_entry(
    std::span<const std::uint8_t, kRankingEntryByteSize> raw) noexcept {
    ModeRanking out;
    out.version = detail::read_le_i32(raw, 0U);
    out.cleared = (raw[4U] != 0U);
    for (std::size_t i = 0; i < 3U; ++i) {
        out.top_stages[i] = detail::read_le_i32(raw, 5U + i * 4U);
        out.top_scores[i] = detail::read_le_i32(raw, 17U + i * 4U);
        out.top_speeds[i] = detail::read_le_i32(raw, 29U + i * 4U);
    }
    out.max_stage = out.top_stages[0];
    out.max_score = out.top_scores[0];
    out.max_speed = out.top_speeds[0];
    return out;
}

void encode_mode_entry(const ModeRanking& mode,
                       std::span<std::uint8_t, kRankingEntryByteSize> raw) noexcept {
    const auto stages = normalized_triple(mode.top_stages, mode.max_stage);
    const auto scores = normalized_triple(mode.top_scores, mode.max_score);
    const auto speeds = normalized_triple(mode.top_speeds, mode.max_speed);

    detail::write_le_i32(raw, 0U, mode.version);
    raw[4U] = mode.cleared ? 1U : 0U;
    for (std::size_t i = 0; i < 3U; ++i) {
        detail::write_le_i32(raw, 5U + i * 4U, stages[i]);
        detail::write_le_i32(raw, 17U + i * 4U, scores[i]);
        detail::write_le_i32(raw, 29U + i * 4U, speeds[i]);
    }
    detail::write_le_i32(raw, 41U, compute_mode_ranking_checksum(mode));
}

}  // namespace

RankingData default_ranking_data() noexcept {
    return RankingData{};
}

void record_mode_ranking(ModeRanking& mode,
                         std::int32_t stage,
                         std::int32_t score,
                         std::int32_t speed,
                         bool mark_cleared) noexcept {
    mode.top_stages = normalized_triple(mode.top_stages, mode.max_stage);
    mode.top_scores = normalized_triple(mode.top_scores, mode.max_score);
    mode.top_speeds = normalized_triple(mode.top_speeds, mode.max_speed);

    insert_top3_descending(mode.top_stages, stage);
    insert_top3_descending(mode.top_scores, score);
    insert_top3_descending(mode.top_speeds, speed);

    mode.max_stage = mode.top_stages[0];
    mode.max_score = mode.top_scores[0];
    mode.max_speed = mode.top_speeds[0];
    mode.cleared = mode.cleared || mark_cleared;
}

std::int32_t compute_mode_ranking_checksum(const ModeRanking& mode) noexcept {
    const auto stages = normalized_triple(mode.top_stages, mode.max_stage);
    const auto scores = normalized_triple(mode.top_scores, mode.max_score);
    const auto speeds = normalized_triple(mode.top_speeds, mode.max_speed);

    std::int32_t sum = checksum_term(mode.version);
    sum += checksum_term(mode.cleared ? 1 : 0);
    for (std::size_t i = 0; i < 3U; ++i) {
        sum += checksum_term(stages[i]);
        sum += checksum_term(scores[i]);
        sum += checksum_term(speeds[i]);
    }
    return sum;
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

std::array<std::uint8_t, kRankingByteSize> serialize_ranking_data(
    const RankingData& data) noexcept {
    std::array<std::uint8_t, kRankingByteSize> out{};
    const auto span = std::span<std::uint8_t, kRankingByteSize>(out);
    encode_mode_entry(data.trial,
                      span.subspan<0U * kRankingEntryByteSize, kRankingEntryByteSize>());
    encode_mode_entry(data.speed,
                      span.subspan<1U * kRankingEntryByteSize, kRankingEntryByteSize>());
    encode_mode_entry(data.panic,
                      span.subspan<2U * kRankingEntryByteSize, kRankingEntryByteSize>());
    encode_mode_entry(data.gun,
                      span.subspan<3U * kRankingEntryByteSize, kRankingEntryByteSize>());
    return out;
}

Result<RankingData> load_ranking_data_from_file(const std::filesystem::path& path) {
    auto bytes = detail::read_binary_file(path, "Ranking");
    if (!bytes.ok()) {
        return Result<RankingData>::failure(bytes.error());
    }
    return parse_ranking_data(bytes.value());
}

Result<bool> save_ranking_data_to_file(const std::filesystem::path& path,
                                       const RankingData& data) {
    const auto bytes = serialize_ranking_data(data);
    return detail::write_binary_file(path, bytes, "Ranking");
}

}  // namespace smashset
