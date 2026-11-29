#include "core/save_transfer.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "core/asset_locator.hpp"
#include "core/binary_io.hpp"
#include "core/zip_archive.hpp"

namespace smashset {
namespace {

constexpr std::array<std::uint8_t, 4> kMagic{'S', 'S', 'M', 'C'};
constexpr std::size_t kHeaderSize = 8;
constexpr std::size_t kChecksumSize = 4;
constexpr std::uint32_t kSyncWord = 0x92E59A6CU;
constexpr std::array kAudibleTones{1200.0, 2400.0};
constexpr std::array kHighFrequencyTones{18400.0, 18800.0};

constexpr std::array<std::string_view, 3> kSaveNames{
    "GameData.sav", "KeyItemSet.sav", "Ranking.sav",
};
constexpr std::array<std::size_t, 3> kSaveSizes{
    kGameDataByteSize, kKeyItemSetByteSize, kRankingByteSize,
};

std::filesystem::path save_path(const AssetLocator& locator, std::string_view name) {
    if (auto existing = locator.resolve("Save/" + std::string(name))) {
        return *existing;
    }
    return locator.resolve("Save").value_or(locator.data_root() / "Save") / name;
}

Result<bool> replace_save_file(const std::filesystem::path& path,
                               std::span<const std::uint8_t> bytes) {
    auto temporary = path;
    temporary += ".memory-card.tmp";
    if (auto written = detail::write_binary_file(temporary, bytes, "Memory Card"); !written) {
        return written;
    }
    std::error_code error;
    std::filesystem::rename(temporary, path, error);
    if (error) {
        return Result<bool>::failure("Cannot replace " + path.string() + ": " + error.message());
    }
    return Result<bool>::success(true);
}

std::size_t body_size(std::span<const std::uint8_t> header) {
    return header[6] | (static_cast<std::size_t>(header[7]) << 8);
}

bool valid_header(std::span<const std::uint8_t> header) {
    return std::ranges::equal(header.first(4), kMagic) && header[4] == 1 &&
           header[5] <= 1 && body_size(header) > 0 &&
           body_size(header) <= SaveTransferManager::kPayloadSize;
}

// Escape runs of four or more identical bytes. Literal FF bytes are escaped too.
std::vector<std::uint8_t> compress(std::span<const std::uint8_t> bytes) {
    std::vector<std::uint8_t> compressed;
    for (std::size_t i = 0; i < bytes.size();) {
        std::size_t count = 1;
        while (count < 255 && i + count < bytes.size() && bytes[i + count] == bytes[i]) {
            ++count;
        }
        if (count >= 4 || bytes[i] == 0xFF) {
            compressed.insert(compressed.end(), {0xFF, static_cast<std::uint8_t>(count), bytes[i]});
            i += count;
        } else {
            compressed.push_back(bytes[i++]);
        }
    }
    return compressed;
}

}  // namespace

SaveTransferManager::Payload SaveTransferManager::serialize(const SaveTransferSnapshot& snapshot) {
    Payload payload{};
    auto next = std::ranges::copy(serialize_game_data(snapshot.game), payload.begin()).out;
    next = std::ranges::copy(serialize_key_item_set(snapshot.items), next).out;
    std::ranges::copy(serialize_ranking_data(snapshot.ranking), next);
    return payload;
}

Result<SaveTransferSnapshot> SaveTransferManager::parse(const Payload& payload) {
    const std::span bytes{payload};
    const auto game = parse_game_data(bytes.first(kGameDataByteSize));
    const auto items = parse_key_item_set(bytes.subspan(kGameDataByteSize, kKeyItemSetByteSize));
    const auto ranking = parse_ranking_data(bytes.last(kRankingByteSize));
    if (!game || !items || !ranking) {
        return Result<SaveTransferSnapshot>::failure("Invalid Memory Card save data");
    }
    return Result<SaveTransferSnapshot>::success({game.value(), items.value(), ranking.value()});
}

Result<SaveTransferSnapshot> SaveTransferManager::load(const std::filesystem::path& root) {
    const auto recovered = recover(root);
    if (!recovered) {
        return Result<SaveTransferSnapshot>::failure(recovered.error());
    }
    const AssetLocator locator(root);
    const auto game = load_game_data_from_file(save_path(locator, kSaveNames[0]));
    const auto items = load_key_item_set_from_file(save_path(locator, kSaveNames[1]));
    const auto ranking = load_ranking_data_from_file(save_path(locator, kSaveNames[2]));
    return Result<SaveTransferSnapshot>::success({
        game ? game.value() : default_game_data(),
        items ? items.value() : default_key_item_set(),
        ranking ? ranking.value() : default_ranking_data(),
    });
}

Result<bool> SaveTransferManager::restore(const std::filesystem::path& root,
                                          const Payload& payload) {
    if (!parse(payload)) {
        return Result<bool>::failure("Invalid Memory Card save data");
    }
    if (auto recovered = recover(root); !recovered) {
        return recovered;
    }
    const AssetLocator locator(root);
    const auto pending = save_path(locator, ".memory-card.pending");
    if (auto staged = replace_save_file(pending, encode(payload)); !staged) {
        return staged;
    }
    return recover(root);
}

Result<bool> SaveTransferManager::recover(const std::filesystem::path& root) {
    const AssetLocator locator(root);
    const auto pending = save_path(locator, ".memory-card.pending");
    std::error_code error;
    const bool exists = std::filesystem::exists(pending, error);
    if (error) {
        return Result<bool>::failure("Cannot check for a pending Memory Card restore");
    }
    if (!exists) {
        return Result<bool>::success(false);
    }
    const auto bytes = detail::read_binary_file(pending, "Memory Card");
    const auto payload = bytes ? decode(bytes.value()) : std::nullopt;
    if (!payload || !parse(*payload)) {
        return Result<bool>::failure("Cannot read the pending Memory Card restore");
    }
    // Keep the journal until every file is replaced. A restart retries the same snapshot.
    std::size_t offset = 0;
    for (std::size_t i = 0; i < kSaveNames.size(); ++i) {
        auto result = replace_save_file(save_path(locator, kSaveNames[i]),
                                        std::span{*payload}.subspan(offset, kSaveSizes[i]));
        if (!result) {
            return result;
        }
        offset += kSaveSizes[i];
    }
    std::filesystem::remove(pending, error);
    if (error) {
        return Result<bool>::failure("Cannot finish the pending Memory Card restore");
    }
    return Result<bool>::success(true);
}

std::vector<std::string> SaveTransferManager::describe_changes(
    const SaveTransferSnapshot& current, const SaveTransferSnapshot& incoming) {
    std::vector<std::string> changes;
    constexpr std::array names{"TRIAL", "SPEED", "PANIC", "GUN"};
    const std::array old_modes{current.ranking.trial, current.ranking.speed,
                               current.ranking.panic, current.ranking.gun};
    const std::array new_modes{incoming.ranking.trial, incoming.ranking.speed,
                               incoming.ranking.panic, incoming.ranking.gun};
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (i > 0 && old_modes[i - 1].cleared != new_modes[i - 1].cleared) {
            changes.push_back(std::string(names[i]) +
                              (new_modes[i - 1].cleared ? " unlocked" : " locked"));
        }
        const auto append_record = [&](std::string_view label, int old_value, int new_value) {
            if (old_value != new_value) {
                changes.push_back(std::string(names[i]) + " " + std::string(label) + " " +
                                  std::to_string(old_value) + " -> " + std::to_string(new_value));
            }
        };
        append_record("stage", old_modes[i].max_stage, new_modes[i].max_stage);
        append_record("score", old_modes[i].max_score, new_modes[i].max_score);
        append_record("speed", old_modes[i].max_speed, new_modes[i].max_speed);
    }
    for (std::size_t i = 0; i < kKeyItemCount; ++i) {
        const auto delta = incoming.items.owned_counts[i] - current.items.owned_counts[i];
        if (delta != 0) {
            changes.push_back((delta > 0 ? "+" : "") + std::to_string(delta) + " " +
                              std::string(kKeyItemCatalog[i].asset_stem));
        }
    }
    if (current.items.equipped_slots != incoming.items.equipped_slots) {
        changes.emplace_back("Equipped items changed");
    }
    return changes;
}

std::vector<std::uint8_t> SaveTransferManager::encode(const Payload& payload) {
    auto compact = compress(payload);
    const bool use_compression = compact.size() < payload.size();
    const auto body = use_compression ? std::span<const std::uint8_t>(compact) :
                                        std::span<const std::uint8_t>(payload);
    std::vector<std::uint8_t> frame(kMagic.begin(), kMagic.end());
    frame.insert(frame.end(), {1, static_cast<std::uint8_t>(use_compression),
                               static_cast<std::uint8_t>(body.size()),
                               static_cast<std::uint8_t>(body.size() >> 8)});
    frame.insert(frame.end(), body.begin(), body.end());
    const auto checksum = ZipArchive::crc32(frame);
    for (unsigned shift = 0; shift < 32; shift += 8) {
        frame.push_back(static_cast<std::uint8_t>(checksum >> shift));
    }
    return frame;
}

std::optional<SaveTransferManager::Payload> SaveTransferManager::decode(
    std::span<const std::uint8_t> frame) {
    if (frame.size() < kHeaderSize + kChecksumSize || !valid_header(frame) ||
        frame.size() != kHeaderSize + body_size(frame) + kChecksumSize) {
        return std::nullopt;
    }
    const auto checksum = ZipArchive::crc32(frame.first(frame.size() - kChecksumSize));
    for (unsigned i = 0; i < kChecksumSize; ++i) {
        if (frame[frame.size() - kChecksumSize + i] !=
            static_cast<std::uint8_t>(checksum >> (8 * i))) {
            return std::nullopt;
        }
    }
    const auto body = frame.subspan(kHeaderSize, body_size(frame));
    Payload payload{};
    if (frame[5] == 0) {
        if (body.size() != payload.size()) {
            return std::nullopt;
        }
        std::ranges::copy(body, payload.begin());
        return payload;
    }
    std::size_t written = 0;
    for (std::size_t i = 0; i < body.size();) {
        std::uint8_t value = body[i++];
        std::size_t count = 1;
        if (value == 0xFF) {
            if (body.size() - i < 2 || body[i] == 0) {
                return std::nullopt;
            }
            count = body[i++];
            value = body[i++];
        }
        if (count > payload.size() - written) {
            return std::nullopt;
        }
        std::fill_n(payload.begin() + written, count, value);
        written += count;
    }
    return written == payload.size() ? std::optional{payload} : std::nullopt;
}

static std::vector<float> modulate(const SaveTransferManager::Payload& payload,
                                  std::size_t symbol_samples,
                                  const std::array<double, 2>& tones, double amplitude) {
    const auto frame = SaveTransferManager::encode(payload);
    std::vector<float> pcm;
    auto emit_bit = [&](unsigned bit) {
        const double step = 2 * std::numbers::pi * tones[bit] / kSaveModemSampleRate;
        for (std::size_t i = 0; i < symbol_samples; ++i) {
            pcm.push_back(static_cast<float>(amplitude * std::sin(step * i)));
        }
    };
    for (unsigned i = 0; i < 160; ++i) {
        emit_bit(i % 2);
    }
    for (unsigned bit = 32; bit > 0; --bit) {
        emit_bit((kSyncWord >> (bit - 1)) & 1U);
    }
    for (const auto byte : frame) {
        for (unsigned bit = 8; bit > 0; --bit) {
            emit_bit((byte >> (bit - 1)) & 1U);
        }
    }
    // Leave time for the acoustic tail to decay before a sender repeats the frame.
    pcm.resize(pcm.size() + kSaveModemSampleRate / 2, 0);
    return pcm;
}

std::vector<float> modulate_save_transfer(const SaveTransferManager::Payload& payload,
                                         SaveAudioBand band) {
    if (band == SaveAudioBand::HighFrequency) {
        return modulate(payload, kSaveModemSymbolSamples, kHighFrequencyTones, 0.12);
    }
    return modulate(payload, kSaveModemSymbolSamples, kAudibleTones, 0.65);
}

std::vector<float> modulate_legacy_save_transfer(const SaveTransferManager::Payload& payload) {
    return modulate(payload, kSaveModemLegacySymbolSamples, kAudibleTones, 0.65);
}

std::optional<SaveTransferManager::Payload> SaveModemReceiver::consume(std::span<const float> pcm) {
    const auto coefficients = [](const std::array<double, 2>& tones) {
        return std::array{
            2 * std::cos(2 * std::numbers::pi * tones[0] / kSaveModemSampleRate),
            2 * std::cos(2 * std::numbers::pi * tones[1] / kSaveModemSampleRate),
        };
    };
    static const auto audible = coefficients(kAudibleTones);
    static const auto high_frequency = coefficients(kHighFrequencyTones);
    if (auto payload = high_frequency_.consume(pcm, high_frequency)) {
        return payload;
    }
    if (auto payload = slow_.consume(pcm, audible)) {
        return payload;
    }
    return legacy_.consume(pcm, audible);
}

bool SaveModemReceiver::synchronized() const noexcept {
    return high_frequency_.synchronized() || slow_.synchronized() || legacy_.synchronized();
}

template <std::size_t SymbolSamples>
bool SaveModemReceiver::Decoder<SymbolSamples>::synchronized() const noexcept {
    return std::ranges::any_of(phases, &Phase::receiving);
}

template <std::size_t SymbolSamples>
std::optional<SaveTransferManager::Payload> SaveModemReceiver::Decoder<SymbolSamples>::consume(
    std::span<const float> pcm, const std::array<double, 2>& coefficients) {
    for (const float sample : pcm) {
        samples[position] = sample;
        position = (position + 1) % samples.size();
        filled = std::min(filled + 1, samples.size());
        if (filled < samples.size() || position % kPhaseStep != 0) {
            continue;
        }

        std::array<double, 2> previous{}, older{};
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const float value = samples[(position + i) % samples.size()];
            for (std::size_t tone = 0; tone < coefficients.size(); ++tone) {
                const double next = value + coefficients[tone] * previous[tone] - older[tone];
                older[tone] = previous[tone];
                previous[tone] = next;
            }
        }
        const auto energy = [&](std::size_t tone) {
            return previous[tone] * previous[tone] + older[tone] * older[tone] -
                   coefficients[tone] * previous[tone] * older[tone];
        };
        const auto bit = static_cast<std::uint8_t>(energy(1) > energy(0));
        auto& phase = phases[position / kPhaseStep];
        phase.sync = (phase.sync << 1) | bit;
        if (phase.sync == kSyncWord) {
            phase.frame.clear();
            phase.bits = 0;
            phase.byte = 0;
            phase.receiving = true;
            continue;
        }
        if (!phase.receiving) {
            continue;
        }
        phase.byte = static_cast<std::uint8_t>((phase.byte << 1) | bit);
        if (++phase.bits != 8) {
            continue;
        }
        phase.frame.push_back(phase.byte);
        phase.bits = 0;
        if (phase.frame.size() == kHeaderSize && !valid_header(phase.frame)) {
            phase.receiving = false;
        } else if (phase.frame.size() >= kHeaderSize &&
                   phase.frame.size() == kHeaderSize + body_size(phase.frame) + kChecksumSize) {
            phase.receiving = false;
            if (auto payload = SaveTransferManager::decode(phase.frame)) {
                return payload;
            }
        }
    }
    return std::nullopt;
}

}  // namespace smashset
