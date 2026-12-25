#include <emscripten.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/audio_events.hpp"
#include "core/binary_io.hpp"
#include "core/save_transfer.hpp"
#include "core/zip_archive.hpp"

namespace {

using namespace smashset;
const std::filesystem::path kSaveRoot = "/smashset-forever/saves";
std::optional<SaveModemReceiver> receiver;
std::optional<SaveTransferManager::Payload> received;
std::vector<float> outgoing;
std::array<float, 16384> microphone{};
std::string description;

EM_JS(void, mount_save_volume, (), {
    FS.mkdirTree("/smashset-forever/saves");
    FS.mount(IDBFS, {autoPersist: true}, "/smashset-forever/saves");
});

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void smashset_web_mount_save_volume() {
    mount_save_volume();
}

EMSCRIPTEN_KEEPALIVE const char* smashset_web_save_summary() {
    const auto snapshot = SaveTransferManager::load(kSaveRoot);
    description.clear();
    if (!snapshot) {
        return description.c_str();
    }
    const auto& save = snapshot.value();
    description = "TRIAL";
    if (save.ranking.trial.cleared) {
        description += "\nSPEED";
    }
    if (save.ranking.speed.cleared) {
        description += "\nPANIC";
    }
    if (save.ranking.panic.cleared) {
        description += "\nGUN";
    }
    description += "\n";
    for (std::size_t i = 0; i < kKeyItemCount; ++i) {
        if (save.items.owned_counts[i] > 0) {
            description += "\n" + std::string(kKeyItemCatalog[i].asset_stem) + " × " +
                           std::to_string(save.items.owned_counts[i]);
        }
    }
    return description.c_str();
}

EMSCRIPTEN_KEEPALIVE int smashset_web_prepare_save_audio() {
    const auto snapshot = SaveTransferManager::load(kSaveRoot);
    if (!snapshot) {
        return 0;
    }
    outgoing = modulate_save_transfer(SaveTransferManager::serialize(snapshot.value()));
    return static_cast<int>(outgoing.size());
}

EMSCRIPTEN_KEEPALIVE const float* smashset_web_save_audio_samples() {
    return outgoing.data();
}

EMSCRIPTEN_KEEPALIVE void smashset_web_start_save_receiver() {
    received.reset();
    receiver.emplace();
}

EMSCRIPTEN_KEEPALIVE float* smashset_web_save_microphone() {
    return microphone.data();
}

EMSCRIPTEN_KEEPALIVE int smashset_web_save_signal_locked() {
    return receiver && receiver->synchronized();
}

EMSCRIPTEN_KEEPALIVE int smashset_web_submit_save_samples(unsigned count) {
    if (!receiver || count > microphone.size()) {
        return 0;
    }
    const auto payload = receiver->consume(std::span{microphone}.first(count));
    if (payload && SaveTransferManager::parse(*payload)) {
        received = payload;
        receiver.reset();
        return 1;
    }
    return 0;
}

EMSCRIPTEN_KEEPALIVE const char* smashset_web_save_changes() {
    description.clear();
    if (!received) {
        return description.c_str();
    }
    const auto current = SaveTransferManager::load(kSaveRoot);
    const auto incoming = SaveTransferManager::parse(*received);
    if (current && incoming) {
        for (const auto& change : SaveTransferManager::describe_changes(current.value(),
                                                                        incoming.value())) {
            description += change + "\n";
        }
    }
    return description.c_str();
}

EMSCRIPTEN_KEEPALIVE const char* smashset_web_apply_memory_card() {
    description.clear();
    if (!received) {
        description = "No Memory Card received.";
        return description.c_str();
    }
    const auto result = SaveTransferManager::restore(kSaveRoot, *received);
    if (!result) {
        description = result.error();
    }
    return description.c_str();
}

EMSCRIPTEN_KEEPALIVE const char* smashset_web_reset_savegame() {
    const auto result = SaveTransferManager::restore(kSaveRoot, SaveTransferManager::default_payload());
    description = result ? "" : result.error();
    return description.c_str();
}

EMSCRIPTEN_KEEPALIVE void smashset_web_cancel_save_receiver() {
    receiver.reset();
    received.reset();
}

EMSCRIPTEN_KEEPALIVE int smashset_web_extract_save_file(const char* archive_path,
                                                        const char* entry_name,
                                                        const char* output_path,
                                                        unsigned max_size) {
    const auto archive = ZipArchive::open_file(archive_path);
    if (!archive) {
        return -1;
    }
    const std::string_view requested(entry_name);
    const auto* entry = archive.value().find_entry(requested);
    if (!entry && requested.starts_with("Save/")) {
        entry = archive.value().find_entry(requested.substr(5));
    }
    if (!entry) {
        return 0;
    }
    if (entry->uncompressed_size > max_size) {
        return -1;
    }
    const auto bytes = archive.value().extract_entry(entry->normalized_path);
    return bytes && detail::write_binary_file(output_path, bytes.value(), "Memory Card ZIP") ? 1 : -1;
}

EMSCRIPTEN_KEEPALIVE const char* smashset_web_save_cue_path(int success) {
    const auto path = sfx_relative_path(success ? SfxId::Pi : SfxId::Cat2);
    description.assign(path);
    return description.c_str();
}

}  // extern "C"
