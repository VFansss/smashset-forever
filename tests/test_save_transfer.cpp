#include "test_harness.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>

#include "core/binary_io.hpp"
#include "core/save_transfer.hpp"

using namespace smashset;

TEST_CASE("Memory Card preserves all save bytes over weak chunked PCM") {
    SaveTransferSnapshot snapshot{default_game_data(), default_key_item_set(), default_ranking_data()};
    snapshot.items.owned_counts[0] = 2;
    record_mode_ranking(snapshot.ranking.trial, 18, 30000, 400, true);
    const auto payload = SaveTransferManager::serialize(snapshot);
    CHECK(SaveTransferManager::parse(payload).ok());
    CHECK(SaveTransferManager::encode(payload).size() < payload.size());

    auto pcm = modulate_save_transfer(payload);
    pcm.insert(pcm.begin(), 1379, 0.0F);
    for (std::size_t i = 0; i < pcm.size(); ++i) {
        pcm[i] = pcm[i] * 0.00865F + (static_cast<float>((i * 13) % 31) - 15) * 0.00018F;
    }
    SaveModemReceiver receiver;
    for (std::size_t i = 0; i < pcm.size(); i += 517) {
        if (auto received = receiver.consume(
                std::span{pcm}.subspan(i, std::min<std::size_t>(517, pcm.size() - i)))) {
            CHECK(*received == payload);
            return;
        }
    }
    CHECK(false);
}

TEST_CASE("Memory Card recognizes synchronization and accepts legacy senders") {
    const auto payload = SaveTransferManager::serialize(
        {default_game_data(), default_key_item_set(), default_ranking_data()});
    const auto pcm = modulate_legacy_save_transfer(payload);
    SaveModemReceiver receiver;
    CHECK(!receiver.synchronized());
    constexpr std::size_t prefix = 200 * kSaveModemLegacySymbolSamples;
    CHECK(!receiver.consume(std::span{pcm}.first(prefix)));
    CHECK(receiver.synchronized());
    CHECK(receiver.consume(std::span{pcm}.subspan(prefix)) == payload);
}

TEST_CASE("Memory Card receives a high-frequency save without selecting a band") {
    SaveTransferSnapshot snapshot{default_game_data(), default_key_item_set(), default_ranking_data()};
    snapshot.items.owned_counts[0] = 4;
    const auto payload = SaveTransferManager::serialize(snapshot);
    auto pcm = modulate_save_transfer(payload, SaveAudioBand::HighFrequency);
    pcm.insert(pcm.begin(), 971, 0.0F);
    for (std::size_t i = 0; i < pcm.size(); ++i) {
        pcm[i] = pcm[i] * 0.045F + (static_cast<float>((i * 17) % 37) - 18) * 0.00012F;
    }
    SaveModemReceiver receiver;
    for (std::size_t i = 0; i < pcm.size(); i += 1024) {
        if (auto result = receiver.consume(
                std::span{pcm}.subspan(i, std::min<std::size_t>(1024, pcm.size() - i)))) {
            CHECK(*result == payload);
            return;
        }
    }
    CHECK(false);
}

TEST_CASE("Memory Card bounds incompressible frames and rejects corruption") {
    SaveTransferManager::Payload payload{};
    for (std::size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<std::uint8_t>(i);
    }
    auto frame = SaveTransferManager::encode(payload);
    CHECK(frame.size() == payload.size() + 12);
    CHECK(SaveTransferManager::decode(frame) == payload);
    frame[40] ^= 1;
    CHECK(!SaveTransferManager::decode(frame));
    CHECK(!SaveTransferManager::decode(std::span{frame}.first(7)));
}

TEST_CASE("Memory Card locks onto a repeated frame after joining mid-transmission") {
    const auto payload = SaveTransferManager::serialize(
        {default_game_data(), default_key_item_set(), default_ranking_data()});
    const auto pcm = modulate_save_transfer(payload);
    SaveModemReceiver receiver;
    CHECK(!receiver.consume(std::span{pcm}.subspan(220 * kSaveModemSymbolSamples)));
    CHECK(receiver.consume(pcm) == payload);
}

TEST_CASE("Memory Card receives a maximum-size frame with clock drift and a reflection") {
    SaveTransferManager::Payload payload{};
    for (std::size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<std::uint8_t>(43 * i + 7);
    }
    const auto sent = modulate_save_transfer(payload);
    std::vector<float> received(273, 0.0F);
    constexpr double step = 1.00016;
    for (double pos = 0; pos + 1 < sent.size(); pos += step) {
        const auto index = static_cast<std::size_t>(pos);
        const auto direct = sent[index] + (sent[index + 1] - sent[index]) *
                                            static_cast<float>(pos - index);
        const auto reflected = index >= 63 ? sent[index - 63] : 0.0F;
        received.push_back(direct * 0.65F + reflected * 0.20F);
    }
    SaveModemReceiver modem;
    CHECK(modem.consume(received) == payload);
}

TEST_CASE("Memory Card recovers all three files after an interrupted restore") {
    const auto root = std::filesystem::temp_directory_path() /
        ("smashset-memory-card-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{root};
    const auto save = root / "save";
    const std::array<std::uint8_t, 3> sentinel{2, 4, 8};
    CHECK(detail::write_binary_file(save / "KeyConf.sav", sentinel, "test"));
    CHECK(detail::write_binary_file(save / "Forever.dat", sentinel, "test"));
    std::filesystem::create_directory(save / "Ranking.sav");

    SaveTransferSnapshot snapshot{default_game_data(), default_key_item_set(), default_ranking_data()};
    snapshot.items.owned_counts[0] = 3;
    snapshot.game.play_time_frames = 120;
    const auto payload = SaveTransferManager::serialize(snapshot);
    CHECK(!SaveTransferManager::restore(root, payload));
    CHECK(std::filesystem::exists(save / ".memory-card.pending"));
    std::filesystem::remove(save / "Ranking.sav");
    const auto recovered = SaveTransferManager::load(root);
    REQUIRE(recovered.ok());
    CHECK(SaveTransferManager::serialize(recovered.value()) == payload);
    CHECK(!std::filesystem::exists(save / ".memory-card.pending"));

    for (const auto* name : {"KeyConf.sav", "Forever.dat"}) {
        const auto bytes = detail::read_binary_file(save / name, "test");
        REQUIRE(bytes.ok());
        CHECK(std::ranges::equal(bytes.value(), sentinel));
    }
}
