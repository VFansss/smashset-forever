#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "core/game_data.hpp"
#include "core/key_item_set.hpp"
#include "core/ranking.hpp"

namespace smashset {

struct SaveTransferSnapshot {
    GameData game;
    KeyItemSet items;
    RankingData ranking;
};

class SaveTransferManager {
public:
    static constexpr std::size_t kPayloadSize =
        kGameDataByteSize + kKeyItemSetByteSize + kRankingByteSize;
    using Payload = std::array<std::uint8_t, kPayloadSize>;

    [[nodiscard]] static Payload serialize(const SaveTransferSnapshot& snapshot);
    [[nodiscard]] static Result<SaveTransferSnapshot> parse(const Payload& payload);
    [[nodiscard]] static std::vector<std::uint8_t> encode(const Payload& payload);
    [[nodiscard]] static std::optional<Payload> decode(std::span<const std::uint8_t> frame);
    [[nodiscard]] static Result<SaveTransferSnapshot> load(const std::filesystem::path& root);
    [[nodiscard]] static Result<bool> restore(const std::filesystem::path& root,
                                              const Payload& payload);
    [[nodiscard]] static Result<bool> recover(const std::filesystem::path& root);
    [[nodiscard]] static std::vector<std::string> describe_changes(
        const SaveTransferSnapshot& current, const SaveTransferSnapshot& incoming);
};

inline constexpr int kSaveModemSampleRate = 48000;
inline constexpr std::size_t kSaveModemSymbolSamples = 240;
inline constexpr std::size_t kSaveModemLegacySymbolSamples = 120;

enum class SaveAudioBand { Audible, HighFrequency };

[[nodiscard]] std::vector<float> modulate_save_transfer(
    const SaveTransferManager::Payload& payload, SaveAudioBand band = SaveAudioBand::Audible);
[[nodiscard]] std::vector<float> modulate_legacy_save_transfer(
    const SaveTransferManager::Payload& payload);

/// Accepts consecutive mono PCM chunks at kSaveModemSampleRate.
class SaveModemReceiver {
public:
    [[nodiscard]] std::optional<SaveTransferManager::Payload> consume(std::span<const float> pcm);
    [[nodiscard]] bool synchronized() const noexcept;

private:
    static constexpr std::size_t kPhaseStep = 10;
    struct Phase {
        std::uint32_t sync = 0;
        std::uint8_t byte = 0;
        unsigned bits = 0;
        bool receiving = false;
        std::vector<std::uint8_t> frame;
    };

    template <std::size_t SymbolSamples>
    struct Decoder {
        std::array<float, SymbolSamples> samples{};
        std::array<Phase, SymbolSamples / kPhaseStep> phases{};
        std::size_t position = 0;
        std::size_t filled = 0;
        std::optional<SaveTransferManager::Payload> consume(
            std::span<const float> pcm, const std::array<double, 2>& coefficients);
        bool synchronized() const noexcept;
    };
    Decoder<kSaveModemSymbolSamples> slow_;
    Decoder<kSaveModemLegacySymbolSamples> legacy_;
    Decoder<kSaveModemSymbolSamples> high_frequency_;
};

}  // namespace smashset
