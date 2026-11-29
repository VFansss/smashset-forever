#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#ifdef __EMSCRIPTEN__
#include <emscripten/em_js.h>
#include <emscripten/emscripten.h>
#endif

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>
#ifdef __ANDROID__
#include <aaudio/AAudio.h>
#include <atomic>
#endif

#include "core/asset_locator.hpp"
#include "core/asset_source.hpp"
#include "core/audio_events.hpp"
#include "core/binary_io.hpp"
#include "core/build_info.hpp"
#include "core/version_label.hpp"
#include "core/engine.hpp"
#include "core/input.hpp"
#include "core/pe_icon.hpp"
#include "core/private_bundle.hpp"
#include "core/shift_jis.hpp"
#include "core/software_text_renderer.hpp"
#include "core/text_renderer.hpp"
#include "core/types.hpp"
#include "core/zip_archive.hpp"
#include "platform/audio/music_player.hpp"
#include "platform/audio/save_modem_audio.hpp"
#include "platform/audio/sound_player.hpp"
#include "platform/console/console.hpp"
#include "platform/input/sdl_gamepad_manager.hpp"
#ifdef __ANDROID__
#include "core/touch_controls.hpp"
#include "platform/input/touch_overlay_renderer.hpp"
#endif
#include "platform/text/text_renderer_factory.hpp"
#include "translations/original_text_map.hpp"
#include "translations/text_keys.hpp"

namespace {

constexpr std::uint64_t kNsPerSecond = 1'000'000'000ULL;
constexpr std::uint64_t kFixedStepNs = kNsPerSecond / smashset::kFixedTickHz;
constexpr std::uint64_t kMaxFrameDeltaNs = 250'000'000ULL;

#ifdef __ANDROID__
enum class MicrophonePermission { Pending, Granted, Denied };
using MicrophoneReply = std::shared_ptr<std::atomic<MicrophonePermission>>;
#endif

struct CliOptions {
    std::optional<std::filesystem::path> data_dir;
    std::optional<std::filesystem::path> soundfont_path;
    std::optional<std::uint64_t> smoke_frames;
    std::optional<std::string> lang_code;
    bool play_midi = false;
    bool no_audio = false;
    bool debug_mode = false;
    bool infinite_items = false;
    bool software_text = false;
    bool synth_midi = false;
    bool show_version = false;
    bool show_help = false;
    bool console = false;
};

struct AppContext {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    smashset::platform::SdlGamepadManager gamepad_manager;

    smashset::Engine engine;
    smashset::InputState input;
    smashset::platform::SaveModemAudio save_audio;
    bool savedata_open = false;
    bool savedata_syncing = false;
    bool web_close_requested = false;
    unsigned web_pad_held = 0;
    unsigned web_pad_pending = 0;
    int savedata_selection = 0;
    std::optional<Uint64> savedata_reset_at;
    bool savedata_volume_reminder = false;
    std::size_t savedata_page = 0;
    std::array<bool, 4> savedata_keys{};
    std::vector<std::string> savedata_changes;
    std::string savedata_notice;
    std::unique_ptr<smashset::platform::IMusicPlayer> music_player;
    std::unique_ptr<smashset::platform::ISoundPlayer> sound_player;
    std::unique_ptr<smashset::ITextRenderer> text_renderer;

    std::filesystem::path temp_midi_dir;
    std::array<std::optional<std::filesystem::path>, smashset::kMusicTrackCount> temp_midi_paths;

    std::uint64_t last_ticks_ns = 0;
    std::uint64_t accumulator_ns = 0;
    std::uint64_t fps_window_start_ns = 0;
    std::uint32_t fps_window_frames = 0;
    std::uint64_t rendered_frames = 0;
    std::optional<std::uint64_t> smoke_frames;
    bool applied_fullscreen = false;
    bool mouse_left_held = false;
    bool mouse_right_held = false;
    bool mouse_left_pending = false;
    bool mouse_right_pending = false;
#ifdef __ANDROID__
    // On-screen controls in the side bands; hidden while a physical controller or keyboard is in use and
    // shown again on the next touch.
    smashset::TouchControls touch;
    bool touch_visible = true;
    bool foreground = true;
    MicrophoneReply microphone_reply;
    // Key Item icons for the touch radial, uploaded once per original image.
    std::vector<std::pair<const smashset::BmpImage*, SDL_Texture*>> icon_textures;
#endif
};

#ifdef __ANDROID__
/// SDL texture for an original Key Item icon (black is the transparent colour key, as in the game).
[[nodiscard]] SDL_Texture* icon_texture(AppContext& ctx, const smashset::BmpImage* image) {
    if (image == nullptr || image->width <= 0 || image->height <= 0) {
        return nullptr;
    }
    for (const auto& [source, texture] : ctx.icon_textures) {
        if (source == image) {
            return texture;
        }
    }
    std::vector<smashset::Color32> pixels(image->pixels);
    for (auto& px : pixels) {
        if (px.r == 0 && px.g == 0 && px.b == 0) {
            px.a = 0;
        }
    }
    SDL_Texture* texture = SDL_CreateTexture(
        ctx.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, image->width, image->height);
    if (texture != nullptr) {
        SDL_UpdateTexture(texture,
                          nullptr,
                          pixels.data(),
                          image->width * static_cast<int>(sizeof(smashset::Color32)));
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    }
    ctx.icon_textures.emplace_back(image, texture);
    return texture;
}
#endif

#ifdef __EMSCRIPTEN__
AppContext* g_emscripten_ctx = nullptr;
#endif

[[nodiscard]] CliOptions parse_cli(int argc, char* argv[]) {
    CliOptions opts;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--data-dir" && i + 1 < argc) {
            opts.data_dir = std::filesystem::path(argv[++i]);
        } else if (arg == "--soundfont" && i + 1 < argc) {
            opts.soundfont_path = std::filesystem::path(argv[++i]);
        } else if (arg == "--smoke-frames" && i + 1 < argc) {
            const std::string_view count_sv(argv[++i]);
            std::uint64_t parsed = 0;
            const auto [ptr, ec] =
                std::from_chars(count_sv.data(), count_sv.data() + count_sv.size(), parsed);
            if (ec == std::errc{} && ptr == count_sv.data() + count_sv.size()) {
                opts.smoke_frames = parsed;
            }
        } else if (arg == "--lang" && i + 1 < argc) {
            opts.lang_code = std::string(argv[++i]);
        } else if (arg == "--play-midi") {
            opts.play_midi = true;
        } else if (arg == "--no-audio") {
            opts.no_audio = true;
        } else if (arg == "--debug") {
            opts.debug_mode = true;
        } else if (arg == "--infinite-items") {
            opts.infinite_items = true;
        } else if (arg == "--console") {
            opts.console = true;
        } else if (arg == "--software-text") {
            opts.software_text = true;
        } else if (arg == "--synth-midi") {
            opts.synth_midi = true;
        } else if (arg == "--version" || arg == "-V") {
            opts.show_version = true;
        } else if (arg == "--help" || arg == "-h") {
            opts.show_help = true;
        }
    }
    return opts;
}

void print_version_info() {
    std::cout << smashset::build_info::kAppName << ' ' << smashset::build_info::kAppVersionLabel
              << " (" << smashset::build_info::kAppLicense << ")\n";
    if (smashset::is_private_bundle_enabled()) {
        std::cout << "PRIVATE BUILD — DO NOT REDISTRIBUTE\n";
    }
}

void print_help_info() {
    print_version_info();
    std::cout << "Usage: smashset [options]\n"
              << "  --data-dir <dir|zip>   Path to SmashSet folder or SmashSet.zip archive\n"
              << "  --lang <code>          Initial language (en, ja, it, or Lang/<code>.txt)\n"
              << "  --debug                Enable one-way Debug Unlock Mode\n"
              << "  --infinite-items       Enable infinite hotbar & shield charges\n"
              << "  --console              Windows: open a console window for log output\n"
              << "  --software-text        Force portable GNU Unifont JP software text renderer\n"
              << "  --synth-midi           Force portable in-memory General MIDI synthesizer\n"
              << "  --soundfont <path.sf2> Load Roland GS/GM SoundFont (forces in-memory synth)\n"
              << "  --smoke-frames <N>     Run N deterministic ticks cleanly and exit\n"
              << "  --play-midi            Keep MIDI playback active during --smoke-frames\n"
              << "  --no-audio             Disable music and SFX playback\n"
              << "  --version, -V          Print version and exit\n"
              << "  --help, -h             Print this help message and exit\n"
              << "Repository: " << smashset::build_info::kRepoUrl << '\n';
}

[[nodiscard]] std::optional<std::uint8_t> sdl_scancode_to_dik(SDL_Scancode scancode) noexcept {
    using namespace smashset::dik;
    switch (scancode) {
        case SDL_SCANCODE_ESCAPE: return kEscape;
        case SDL_SCANCODE_1: return k1;
        case SDL_SCANCODE_2: return k2;
        case SDL_SCANCODE_3: return k3;
        case SDL_SCANCODE_4: return k4;
        case SDL_SCANCODE_5: return k5;
        case SDL_SCANCODE_6: return k6;
        case SDL_SCANCODE_7: return k7;
        case SDL_SCANCODE_8: return k8;
        case SDL_SCANCODE_9: return k9;
        case SDL_SCANCODE_0: return k0;
        case SDL_SCANCODE_MINUS: return kMinus;
        case SDL_SCANCODE_EQUALS: return kEquals;
        case SDL_SCANCODE_BACKSPACE: return kBackspace;
        case SDL_SCANCODE_TAB: return kTab;
        case SDL_SCANCODE_Q: return kQ;
        case SDL_SCANCODE_W: return kW;
        case SDL_SCANCODE_E: return kE;
        case SDL_SCANCODE_R: return kR;
        case SDL_SCANCODE_T: return kT;
        case SDL_SCANCODE_Y: return kY;
        case SDL_SCANCODE_U: return kU;
        case SDL_SCANCODE_I: return kI;
        case SDL_SCANCODE_O: return kO;
        case SDL_SCANCODE_P: return kP;
        case SDL_SCANCODE_LEFTBRACKET: return kLBracket;
        case SDL_SCANCODE_RIGHTBRACKET: return kRBracket;
        case SDL_SCANCODE_RETURN: return kReturn;
        case SDL_SCANCODE_LCTRL: return kLControl;
        case SDL_SCANCODE_A: return kA;
        case SDL_SCANCODE_S: return kS;
        case SDL_SCANCODE_D: return kD;
        case SDL_SCANCODE_F: return kF;
        case SDL_SCANCODE_G: return kG;
        case SDL_SCANCODE_H: return kH;
        case SDL_SCANCODE_J: return kJ;
        case SDL_SCANCODE_K: return kK;
        case SDL_SCANCODE_L: return kL;
        case SDL_SCANCODE_SEMICOLON: return kSemicolon;
        case SDL_SCANCODE_APOSTROPHE: return kApostrophe;
        case SDL_SCANCODE_GRAVE: return kGrave;
        case SDL_SCANCODE_LSHIFT: return kLShift;
        case SDL_SCANCODE_BACKSLASH: return kBackslash;
        case SDL_SCANCODE_Z: return kZ;
        case SDL_SCANCODE_X: return kX;
        case SDL_SCANCODE_C: return kC;
        case SDL_SCANCODE_V: return kV;
        case SDL_SCANCODE_B: return kB;
        case SDL_SCANCODE_N: return kN;
        case SDL_SCANCODE_M: return kM;
        case SDL_SCANCODE_COMMA: return kComma;
        case SDL_SCANCODE_PERIOD: return kPeriod;
        case SDL_SCANCODE_SLASH: return kSlash;
        case SDL_SCANCODE_RSHIFT: return kRShift;
        case SDL_SCANCODE_KP_MULTIPLY: return kMultiply;
        case SDL_SCANCODE_LALT: return kLAlt;
        case SDL_SCANCODE_SPACE: return kSpace;
        case SDL_SCANCODE_CAPSLOCK: return kCapital;
        case SDL_SCANCODE_F1: return kF1;
        case SDL_SCANCODE_F2: return kF2;
        case SDL_SCANCODE_F3: return kF3;
        case SDL_SCANCODE_F4: return kF4;
        case SDL_SCANCODE_F5: return kF5;
        case SDL_SCANCODE_F6: return kF6;
        case SDL_SCANCODE_F7: return kF7;
        case SDL_SCANCODE_F8: return kF8;
        case SDL_SCANCODE_F9: return kF9;
        case SDL_SCANCODE_F10: return kF10;
        case SDL_SCANCODE_KP_7: return kNumpad7;
        case SDL_SCANCODE_KP_8: return kNumpad8;
        case SDL_SCANCODE_KP_9: return kNumpad9;
        case SDL_SCANCODE_KP_MINUS: return kSubtract;
        case SDL_SCANCODE_KP_4: return kNumpad4;
        case SDL_SCANCODE_KP_5: return kNumpad5;
        case SDL_SCANCODE_KP_6: return kNumpad6;
        case SDL_SCANCODE_KP_PLUS: return kAdd;
        case SDL_SCANCODE_KP_1: return kNumpad1;
        case SDL_SCANCODE_KP_2: return kNumpad2;
        case SDL_SCANCODE_KP_3: return kNumpad3;
        case SDL_SCANCODE_KP_0: return kNumpad0;
        case SDL_SCANCODE_KP_PERIOD: return kDecimal;
        case SDL_SCANCODE_F11: return kF11;
        case SDL_SCANCODE_F12: return kF12;
        case SDL_SCANCODE_KP_ENTER: return kNumpadEnter;
        case SDL_SCANCODE_RCTRL: return kRControl;
        case SDL_SCANCODE_KP_DIVIDE: return kDivide;
        case SDL_SCANCODE_RALT: return kRAlt;
        case SDL_SCANCODE_HOME: return kHome;
        case SDL_SCANCODE_UP: return kUp;
        case SDL_SCANCODE_PAGEUP: return kPageUp;
        case SDL_SCANCODE_LEFT: return kLeft;
        case SDL_SCANCODE_RIGHT: return kRight;
        case SDL_SCANCODE_END: return kEnd;
        case SDL_SCANCODE_DOWN: return kDown;
        case SDL_SCANCODE_PAGEDOWN: return kPageDown;
        case SDL_SCANCODE_INSERT: return kInsert;
        case SDL_SCANCODE_DELETE: return kDelete;
        case SDL_SCANCODE_LGUI: return kLWin;
        // Android system Back (button or gesture): same as ESC (back / pause).
        case SDL_SCANCODE_AC_BACK: return kEscape;
        default: return std::nullopt;
    }
}

struct DiscoveredAssetConfig {
    std::unique_ptr<smashset::IAssetSource> source;
    std::optional<std::filesystem::path> writable_save_root;
    std::string label;
};

[[nodiscard]] std::optional<DiscoveredAssetConfig> try_open_path_source(
    const std::filesystem::path& candidate) {
    if (smashset::is_zip_archive_path(candidate)) {
        auto zip = smashset::ZipArchive::open_file(candidate);
        if (!zip.ok()) {
            return std::nullopt;
        }
        DiscoveredAssetConfig cfg;
        cfg.label = candidate.string();
        cfg.source =
            std::make_unique<smashset::ZipAssetSource>(std::move(zip.value()), candidate.string());
        return cfg;
    }

    if (const auto dir = smashset::AssetLocator::discover_data_root(
            candidate, std::nullopt, std::filesystem::path{});
        dir.has_value()) {
        DiscoveredAssetConfig cfg;
        cfg.label = dir->string();
        cfg.writable_save_root = *dir;
        cfg.source = std::make_unique<smashset::DirectoryAssetSource>(*dir);
        return cfg;
    }
    return std::nullopt;
}

[[nodiscard]] bool source_has_game_data(const smashset::IAssetSource& source) {
    return source.exists("Data/BMP/Palette");
}

/// Looks in `base` for: SmashSet.zip, any other .zip holding the game, or an extracted folder (base itself or
/// one subfolder level, e.g. smash23/Data). Candidates are tried in a stable, sorted order.
[[nodiscard]] std::optional<DiscoveredAssetConfig> find_assets_near(const std::filesystem::path& base) {
    std::error_code ec;
    if (base.empty() || !std::filesystem::is_directory(base, ec)) {
        return std::nullopt;
    }
    if (auto match = try_open_path_source(base)) {
        return match;
    }
    std::vector<std::filesystem::path> zips;
    std::vector<std::filesystem::path> dirs;
    for (const auto& entry : std::filesystem::directory_iterator(base, ec)) {
        if (entry.is_directory(ec)) {
            dirs.push_back(entry.path());
        } else if (smashset::is_zip_archive_path(entry.path())) {
            zips.push_back(entry.path());
        }
    }
    std::sort(zips.begin(), zips.end());
    std::sort(dirs.begin(), dirs.end());
    std::stable_partition(zips.begin(), zips.end(), [](const std::filesystem::path& p) {
        return SDL_strcasecmp(p.filename().string().c_str(), "SmashSet.zip") == 0;
    });
    for (const auto& zip : zips) {
        if (auto match = try_open_path_source(zip); match && source_has_game_data(*match->source)) {
            return match;
        }
    }
    for (const auto& dir : dirs) {
        if (auto match = try_open_path_source(dir)) {
            return match;
        }
    }
    return std::nullopt;
}

[[nodiscard]] DiscoveredAssetConfig discover_asset_config(
    const CliOptions& opts,
    const std::optional<std::filesystem::path>& env_dir,
    const std::filesystem::path& cwd,
    const std::filesystem::path& exe_dir) {
    if (opts.data_dir.has_value()) {
        if (auto match = try_open_path_source(*opts.data_dir)) {
            return std::move(*match);
        }
    }
    if (env_dir.has_value()) {
        if (auto match = try_open_path_source(*env_dir)) {
            return std::move(*match);
        }
    }
    if (const auto cwd_dir = smashset::AssetLocator::discover_data_root(
            std::nullopt, std::nullopt, cwd);
        cwd_dir.has_value()) {
        DiscoveredAssetConfig cfg;
        cfg.label = cwd_dir->string();
        cfg.writable_save_root = *cwd_dir;
        cfg.source = std::make_unique<smashset::DirectoryAssetSource>(*cwd_dir);
        return cfg;
    }
    // Friendly lookup next to the executable (and in the working directory): any extracted game folder or
    // any original .zip (e.g. smash23.zip from archive.org), so players can just drop it beside smashset.exe.
    for (const auto& base : {cwd, exe_dir}) {
        if (auto match = find_assets_near(base)) {
            return std::move(*match);
        }
    }
    const auto embedded = smashset::embedded_private_bundle_bytes();
    if (!embedded.empty()) {
        if (auto zip = smashset::ZipArchive::open_view(embedded); zip.ok()) {
            DiscoveredAssetConfig cfg;
            cfg.label = "<embedded private bundle>";
            cfg.source = std::make_unique<smashset::ZipAssetSource>(
                std::move(zip.value()), "<embedded private bundle>");
            return cfg;
        }
    }
    return DiscoveredAssetConfig{};
}

[[nodiscard]] std::optional<std::filesystem::path> materialize_music_from_source(
    AppContext& ctx,
    const smashset::IAssetSource& source,
    smashset::MusicTrack track) {
    const auto idx = static_cast<std::size_t>(track);
    if (idx >= ctx.temp_midi_paths.size()) {
        return std::nullopt;
    }

    const std::string_view rel = smashset::music_track_relative_path(track);
    if (const auto fs_path = source.resolve_filesystem_path(rel); fs_path.has_value()) {
        return fs_path;
    }
    if (ctx.temp_midi_paths[idx].has_value()) {
        return ctx.temp_midi_paths[idx];
    }

    const auto bytes = source.read_bytes(rel);
    if (!bytes.ok() || bytes.value().empty()) {
        return std::nullopt;
    }

    if (ctx.temp_midi_dir.empty()) {
        ctx.temp_midi_dir = std::filesystem::temp_directory_path() /
                            ("smashset_midi_" + std::to_string(SDL_GetTicksNS()));
    }
    const std::filesystem::path temp_path =
        ctx.temp_midi_dir / ("track_" + std::to_string(idx) + ".mid");
    if (!smashset::detail::write_binary_file(temp_path, bytes.value(), "midi").ok()) {
        return std::nullopt;
    }
    ctx.temp_midi_paths[idx] = temp_path;
    return ctx.temp_midi_paths[idx];
}

[[nodiscard]] std::optional<std::filesystem::path> resolve_or_materialize_music(
    AppContext& ctx,
    smashset::MusicTrack track) {
    const smashset::IAssetSource* source = ctx.engine.asset_source();
    if (source == nullptr) {
        return std::nullopt;
    }
    return materialize_music_from_source(ctx, *source, track);
}

void dispatch_audio_commands(AppContext& ctx) {
    for (const auto& cmd : ctx.engine.take_audio_commands()) {
        switch (cmd.type) {
            case smashset::AudioCommandType::PlayMusic: {
                if (ctx.music_player->name() != "NullMusicPlayer") {
                    const std::string_view rel = smashset::music_track_relative_path(cmd.music_track);
                    bool started = false;
                    if (const auto bytes = ctx.engine.read_asset_bytes(rel);
                        bytes.ok() && !bytes.value().empty()) {
                        started = ctx.music_player->play_from_memory(bytes.value(), cmd.loop);
                    }
                    if (!started) {
                        const auto path = resolve_or_materialize_music(ctx, cmd.music_track);
                        if (path.has_value()) {
                            ctx.music_player->play(*path, cmd.loop);
                        }
                    }
                }
                break;
            }
            case smashset::AudioCommandType::StopMusic:
                ctx.music_player->stop();
                break;
            case smashset::AudioCommandType::PlaySfx:
                ctx.sound_player->play(cmd.sfx_id);
                break;
        }
    }
}

std::array<bool, 4> savedata_controls(const AppContext& ctx) {
    const auto& keys = ctx.input.keys;
    const auto& bindings = ctx.engine.key_config().p1;
    const auto& pad = ctx.input.pads[0];
    using namespace smashset::dik;
    return {
        keys[kUp] || keys[bindings.up] || pad.up,
        keys[kDown] || keys[bindings.down] || pad.down,
        keys[kReturn] || keys[bindings.action[0]] || pad.action || pad.pause,
        keys[kEscape] || keys[kBackspace] || pad.cancel,
    };
}

#ifdef __ANDROID__
void SDLCALL savedata_microphone_permission(void* userdata, const char*, bool granted) {
    // The SDL callback can arrive after the game activity or the request has been closed.
    const std::unique_ptr<MicrophoneReply> reply(static_cast<MicrophoneReply*>(userdata));
    (*reply)->store(granted ? MicrophonePermission::Granted : MicrophonePermission::Denied);
}

void request_savedata_microphone(AppContext& ctx) {
    ctx.microphone_reply =
        std::make_shared<std::atomic<MicrophonePermission>>(MicrophonePermission::Pending);
    auto callback_reply = std::make_unique<MicrophoneReply>(ctx.microphone_reply);
    auto* userdata = callback_reply.release();
    if (!SDL_RequestAndroidPermission("android.permission.RECORD_AUDIO",
                                      savedata_microphone_permission, userdata)) {
        callback_reply.reset(userdata);
        ctx.microphone_reply.reset();
        ctx.savedata_notice = "Could not request microphone access.";
        return;
    }
    ctx.savedata_notice = "Waiting for microphone permission...";
}
#endif

#ifdef __EMSCRIPTEN__
EM_JS(void, smashset_sync_memory_card, (int reset), {
    FS.syncfs(false, (err) => Module._smashset_web_memory_card_synced(err ? 0 : 1, reset));
});
#endif

void close_savedata(AppContext& ctx) {
    ctx.save_audio.cancel();
    ctx.savedata_reset_at.reset();
    ctx.savedata_open = false;
    if (ctx.engine.game_data().bgm_enabled) {
        ctx.music_player->resume();
    }
}

void update_savedata(AppContext& ctx) {
    using AudioState = smashset::platform::SaveModemAudio::State;
    using smashset::SaveTransferManager;
    const auto controls = savedata_controls(ctx);
    if (ctx.savedata_syncing) {
        ctx.savedata_keys = controls;
        return;
    }
    const auto pressed = [&](std::size_t index) {
        return controls[index] && !ctx.savedata_keys[index];
    };
#ifdef __ANDROID__
    if (!ctx.foreground) {
        return;
    }
    if (ctx.microphone_reply) {
        const auto permission = ctx.microphone_reply->load();
        if (pressed(3)) {
            ctx.microphone_reply.reset();
            ctx.savedata_notice = "Transfer canceled.";
        } else if (permission != MicrophonePermission::Pending) {
            ctx.microphone_reply.reset();
            if (permission == MicrophonePermission::Granted) {
                const auto preset = std::to_string(AAUDIO_INPUT_PRESET_UNPROCESSED);
                SDL_SetHint(SDL_HINT_ANDROID_AAUDIO_INPUT_PRESET, preset.c_str());
                ctx.savedata_notice.clear();
                (void)ctx.save_audio.listen();
            } else {
                ctx.savedata_notice = "Allow microphone access in Android settings.";
            }
        }
        ctx.savedata_keys = controls;
        return;
    }
#endif
    if (ctx.savedata_reset_at) {
        if (pressed(3)) {
            ctx.savedata_reset_at.reset();
        } else if (pressed(2) && SDL_GetTicks() >= *ctx.savedata_reset_at) {
            const auto reset = ctx.engine.reset_savegame();
            if (!reset) {
                ctx.savedata_reset_at.reset();
                ctx.savedata_notice = reset.error();
            } else {
#ifdef __EMSCRIPTEN__
                ctx.savedata_syncing = true;
                ctx.savedata_notice = "Saving reset...";
                smashset_sync_memory_card(1);
#else
                close_savedata(ctx);
#endif
            }
        }
        ctx.savedata_keys = controls;
        return;
    }
    const auto previous = ctx.save_audio.state();
    ctx.save_audio.update();
    const auto state = ctx.save_audio.state();
    if (state == AudioState::Received && previous != state) {
        const auto incoming = SaveTransferManager::parse(*ctx.save_audio.received());
        ctx.savedata_changes = SaveTransferManager::describe_changes(
            ctx.engine.memory_card(), incoming.value());
        ctx.savedata_page = 0;
    }

    if (pressed(3)) {
        if (state == AudioState::Sending || state == AudioState::Listening ||
            state == AudioState::Received) {
            ctx.save_audio.cancel();
            ctx.savedata_notice = state == AudioState::Sending ? "Sending stopped." :
                                                               "Transfer canceled.";
        } else {
            close_savedata(ctx);
        }
    } else if (state == AudioState::Received) {
        if (pressed(0) && ctx.savedata_page >= 9) {
            ctx.savedata_page -= 9;
        }
        if (pressed(1) && ctx.savedata_page + 9 < ctx.savedata_changes.size()) {
            ctx.savedata_page += 9;
        }
        if (pressed(2)) {
            const auto restored = ctx.engine.restore_memory_card(*ctx.save_audio.received());
            ctx.save_audio.cancel();
            if (restored) {
#ifdef __EMSCRIPTEN__
                ctx.savedata_syncing = true;
                ctx.savedata_notice = "Saving Memory Card...";
                smashset_sync_memory_card(0);
#else
                ctx.savedata_notice = "Memory Card restored.";
                ctx.sound_player->play(smashset::SfxId::Pi);
#endif
            } else {
                ctx.savedata_notice = restored.error();
                ctx.sound_player->play(smashset::SfxId::Cat2);
            }
        }
    } else if (state != AudioState::Sending && state != AudioState::Listening) {
        if (pressed(0) || pressed(1)) {
            ctx.savedata_selection = (ctx.savedata_selection + (pressed(0) ? 3 : 1)) % 4;
        }
        if (pressed(2)) {
            ctx.savedata_notice.clear();
            ctx.savedata_volume_reminder = false;
            ctx.sound_player->stop_all();
            if (ctx.savedata_selection == 0) {
                ctx.savedata_volume_reminder =
                    ctx.save_audio.send(SaveTransferManager::serialize(ctx.engine.memory_card()));
            } else if (ctx.savedata_selection == 1) {
#ifdef __ANDROID__
                request_savedata_microphone(ctx);
#else
                (void)ctx.save_audio.listen();
#endif
            } else if (ctx.savedata_selection == 2) {
                ctx.save_audio.cancel();
                ctx.savedata_reset_at = SDL_GetTicks() + 15000;
            } else {
                close_savedata(ctx);
            }
        }
    }
    ctx.savedata_keys = controls;
}

void render_savedata(AppContext& ctx) {
    using AudioState = smashset::platform::SaveModemAudio::State;
    std::vector<std::string> lines{"SAVEDATA", ""};
    const auto state = ctx.save_audio.state();
    if (ctx.savedata_reset_at) {
        lines.emplace_back("DANGER - Reset Savegame");
        lines.emplace_back("");
        lines.emplace_back("Erases all progress, unlocks, items, and records.");
        lines.emplace_back("Keeps key settings and Forever.dat.");
        lines.emplace_back("");
        const auto now = SDL_GetTicks();
        if (ctx.savedata_syncing) {
            lines.push_back(ctx.savedata_notice);
        } else if (now < *ctx.savedata_reset_at) {
            const auto seconds = (*ctx.savedata_reset_at - now + 999) / 1000;
            lines.emplace_back("Confirm in " + std::to_string(seconds) + "s. Back to cancel.");
        } else {
            lines.emplace_back("Press Confirm again to reset. Back to cancel.");
        }
    } else if (state == AudioState::Received) {
        lines.emplace_back("Changes to this save:");
        if (ctx.savedata_changes.empty()) {
            lines.emplace_back("No changes to unlocks, records or items.");
        }
        const auto end = std::min(ctx.savedata_page + 9, ctx.savedata_changes.size());
        for (std::size_t i = ctx.savedata_page; i < end; ++i) {
            lines.push_back(ctx.savedata_changes[i]);
        }
        if (ctx.savedata_changes.size() > 9) {
            lines.emplace_back("Up / down to review more changes");
        }
        lines.emplace_back("Confirm: overwrite save     Back: cancel");
    } else if (state == AudioState::Sending || state == AudioState::Listening) {
        lines.push_back(ctx.save_audio.message());
        if (state == AudioState::Sending) {
            lines.emplace_back("");
            lines.emplace_back("Near-ultrasonic signal. You may not hear it.");
            lines.emplace_back("Set media volume to maximum. Lower it if it crackles.");
            lines.emplace_back("Bring the speaker close to the receiving microphone.");
            lines.emplace_back("");
        } else {
            const auto level = ctx.save_audio.microphone_db();
            if (level) {
                const auto bars = static_cast<std::size_t>((*level + 60) / 5);
                lines.push_back("Mic [" + std::string(bars, '#') + std::string(12 - bars, '-') +
                                "] " + std::to_string(*level) + " dBFS");
            } else {
                lines.emplace_back("Mic: waiting for audio samples...");
            }
            lines.emplace_back(ctx.save_audio.signal_locked() ?
                                   "Signal locked. Receiving data..." : "Searching for signal...");
        }
        lines.emplace_back("Back: cancel");
    } else {
        const auto option = [&](int index, const char* label) {
            lines.push_back(std::string(index == ctx.savedata_selection ? "  > " : "    ") + label);
        };
        lines.emplace_back("--- Transfer savedata using speaker/microphone");
        lines.emplace_back("");
        option(0, "Send audio");
        option(1, "Receive audio");
        lines.emplace_back("");
        lines.emplace_back("--- DANGER - Reset Savegame");
        lines.emplace_back("");
        option(2, "Reset savegame");
        lines.emplace_back("");
        option(3, "Exit");
        lines.emplace_back("");
        lines.push_back(ctx.savedata_notice.empty() ? ctx.save_audio.message() : ctx.savedata_notice);
        if (ctx.savedata_volume_reminder) {
            lines.emplace_back("Remember to lower the media volume.");
        }
    }
    ctx.engine.draw_savedata_panel(lines);
}

std::size_t preload_sound_effects(const smashset::Engine& engine,
                                  smashset::platform::ISoundPlayer& player) {
    if (!player.is_available()) {
        return 0;
    }
    std::size_t loaded = 0;
    for (std::size_t raw = smashset::kSfxMinId; raw <= smashset::kSfxMaxId; ++raw) {
        const auto id = static_cast<smashset::SfxId>(raw);
        const std::string_view rel = smashset::sfx_relative_path(id);
        if (const auto path = engine.resolve_asset(rel); path.has_value()) {
            if (player.load(id, *path)) {
                ++loaded;
            }
            continue;
        }
        if (const auto bytes = engine.read_asset_bytes(rel); bytes.ok()) {
            if (player.load_from_memory(id, bytes.value())) {
                ++loaded;
            }
        }
    }
    return loaded;
}

void render_loading_splash(SDL_Renderer* renderer) noexcept {
    if (renderer == nullptr) {
        return;
    }
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_SetRenderDrawColor(renderer, 0, 255, 0, 255);
#ifdef __ANDROID__
    // No logical presentation here: center the text in output pixels, scaled like the 640x480 picture.
    int out_w = 0;
    int out_h = 0;
    SDL_GetRenderOutputSize(renderer, &out_w, &out_h);
    const float scale = std::max(1.0f, static_cast<float>(out_h) / 480.0f);
    SDL_SetRenderScale(renderer, scale, scale);
    SDL_RenderDebugText(renderer,
                        static_cast<float>(out_w) / (2.0f * scale) - 56.0f,
                        static_cast<float>(out_h) / (2.0f * scale) - 4.0f,
                        "Now Loading...");
    SDL_SetRenderScale(renderer, 1.0f, 1.0f);
#else
    SDL_RenderDebugText(renderer, 264.0f, 236.0f, "Now Loading...");
#endif
    SDL_RenderPresent(renderer);
}

void sync_fullscreen_and_cursor(AppContext& ctx) noexcept {
    if (ctx.window == nullptr || ctx.smoke_frames.has_value()) {
        return;
    }
    const bool desired = ctx.engine.fullscreen_enabled();
    if (desired == ctx.applied_fullscreen) {
        return;
    }
    if (SDL_SetWindowFullscreen(ctx.window, desired)) {
        ctx.applied_fullscreen = desired;
        if (desired) {
            SDL_HideCursor();
        } else {
            SDL_ShowCursor();
        }
    }
}

[[nodiscard]] bool load_soundfont_file_into_player(smashset::platform::IMusicPlayer& player,
                                                   const std::filesystem::path& path,
                                                   bool unlink_after_read) {
    auto bytes = smashset::detail::read_binary_file(path, "soundfont");
    if (unlink_after_read) {
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }
    if (!bytes.ok() || bytes.value().empty()) {
        return false;
    }
    return player.load_soundfont_from_memory(bytes.value());
}

}  // namespace

#ifdef __EMSCRIPTEN__
EM_JS(void, smashset_notify_web_ready, (int has_soundfont), {
    if (window.SmashSetWeb && typeof window.SmashSetWeb.onRuntimeReady === "function") {
        window.SmashSetWeb.onRuntimeReady(Boolean(has_soundfont));
    }
})

EM_JS(void, smashset_notify_web_exit, (), {
    if (window.SmashSetWeb && typeof window.SmashSetWeb.onExit === "function") {
        window.SmashSetWeb.onExit();
    }
})
#endif

SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[]) {
    const CliOptions opts = parse_cli(argc, argv);
    smashset::platform::setup_console(opts.console);
    if (opts.show_help) {
        print_help_info();
        return SDL_APP_SUCCESS;
    }
    if (opts.show_version) {
        print_version_info();
        return SDL_APP_SUCCESS;
    }

    auto ctx = std::make_unique<AppContext>();
    ctx->smoke_frames = opts.smoke_frames;

    std::cout << "[smashset] " << smashset::build_info::kAppName << ' '
              << smashset::build_info::kAppVersionLabel << " (" << smashset::build_info::kAppLicense
              << ")\n";
    if (smashset::is_private_bundle_enabled()) {
        std::cout << "[smashset] PRIVATE BUILD — DO NOT REDISTRIBUTE\n";
    }

#ifdef __EMSCRIPTEN__
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
#endif
#ifdef __ANDROID__
    // Touches drive the on-screen controls only: never turn them into mouse clicks (the original game
    // answers every click with its "Mouse is not used" notice).
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    // Keep the system Back button/gesture inside the game (mapped to ESC) instead of closing the activity.
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    // The game activity is started again in the same process (EXIT -> app menu -> Play, or a new game
    // archive); without this SDL would end the whole process instead.
    SDL_SetHint(SDL_HINT_ANDROID_ALLOW_RECREATE_ACTIVITY, "1");
#endif
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init(VIDEO) failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

#ifdef __EMSCRIPTEN__
    // Follow the canvas CSS size, so SDL upscales the 640x480 frame to the displayed size (like desktop)
    // instead of the browser stretching a 640x480 canvas. No SDL_WINDOW_HIGH_PIXEL_DENSITY: with a
    // devicePixelRatio > 1 SDL kept drawing at CSS size into the larger backing store (frame stuck in the
    // top-left corner); the small remaining DPR step is smoothed by the browser instead.
    constexpr SDL_WindowFlags kWindowFlags = SDL_WINDOW_RESIZABLE;
#elif defined(__ANDROID__)
    // Immersive full screen; the 640x480 picture is letterboxed and the side bands hold the touch controls.
    constexpr SDL_WindowFlags kWindowFlags = SDL_WINDOW_FULLSCREEN;
#else
    constexpr SDL_WindowFlags kWindowFlags = SDL_WINDOW_RESIZABLE;
#endif
    if (!SDL_CreateWindowAndRenderer("SmashSet Forever",
                                     smashset::kDefaultScreenWidth,
                                     smashset::kDefaultScreenHeight,
                                     kWindowFlags,
                                     &ctx->window,
                                     &ctx->renderer)) {
        SDL_Log("SDL_CreateWindowAndRenderer failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

#ifndef __ANDROID__
    // Android letterboxes by hand in SDL_AppIterate (touch controls live in the side bands).
    if (!SDL_SetRenderLogicalPresentation(ctx->renderer,
                                          smashset::kDefaultScreenWidth,
                                          smashset::kDefaultScreenHeight,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        SDL_Log("SDL_SetRenderLogicalPresentation failed: %s", SDL_GetError());
    }
#endif

    ctx->texture = SDL_CreateTexture(ctx->renderer,
                                     SDL_PIXELFORMAT_RGBA32,
                                     SDL_TEXTUREACCESS_STREAMING,
                                     smashset::kDefaultScreenWidth,
                                     smashset::kDefaultScreenHeight);
    if (ctx->texture == nullptr) {
        SDL_Log("SDL_CreateTexture failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    SDL_SetTextureScaleMode(ctx->texture, SDL_SCALEMODE_NEAREST);

    render_loading_splash(ctx->renderer);

    (void)ctx->gamepad_manager.init();
#ifdef __ANDROID__
    // Handhelds with built-in controls (e.g. Retroid Pocket) report a gamepad: start with touch hidden.
    ctx->touch_visible = ctx->gamepad_manager.connected_count() == 0;
#endif

    const bool want_audio =
        !opts.no_audio && (!opts.smoke_frames.has_value() || opts.play_midi);
    bool audio_ready = false;
    if (want_audio) {
        audio_ready = SDL_InitSubSystem(SDL_INIT_AUDIO);
        if (!audio_ready) {
            SDL_Log("SDL audio unavailable (%s); continuing without sound.", SDL_GetError());
        }
    }

    std::optional<std::filesystem::path> env_dir;
    if (const char* env_val = SDL_getenv("SMASHSET_DATA_DIR");
        env_val != nullptr && env_val[0] != '\0') {
        env_dir = std::filesystem::path(env_val);
    }

    std::optional<std::string> requested_lang = opts.lang_code;
    if (!requested_lang.has_value()) {
        if (const char* env_lang = SDL_getenv("SMASHSET_LANG");
            env_lang != nullptr && env_lang[0] != '\0') {
            requested_lang = std::string(env_lang);
        }
    }

    std::optional<std::filesystem::path> requested_soundfont = opts.soundfont_path;
    if (!requested_soundfont.has_value()) {
        if (const char* env_sf2 = SDL_getenv("SMASHSET_SOUNDFONT");
            env_sf2 != nullptr && env_sf2[0] != '\0') {
            requested_soundfont = std::filesystem::path(env_sf2);
        }
    }

    std::filesystem::path exe_dir;
    if (const char* base = SDL_GetBasePath(); base != nullptr) {
        exe_dir = std::filesystem::path(reinterpret_cast<const char8_t*>(base));
    }
    DiscoveredAssetConfig discovered =
        discover_asset_config(opts, env_dir, std::filesystem::current_path(), exe_dir);
#ifdef __EMSCRIPTEN__
    if (discovered.source != nullptr && !opts.smoke_frames.has_value()) {
        discovered.writable_save_root = "/storage/smashset-forever/SmashSetForever";
    }
#endif
    if (!discovered.writable_save_root.has_value() && discovered.source != nullptr &&
        !opts.smoke_frames.has_value()) {
        if (char* pref = SDL_GetPrefPath("smashset-forever", "SmashSetForever"); pref != nullptr) {
            discovered.writable_save_root = std::filesystem::path(pref);
            SDL_free(pref);
        }
    }

    std::cout << "[smashset] Asset source: "
              << (!discovered.label.empty() ? discovered.label : "<not found; diagnostic mode>")
              << '\n';

    if (want_audio && audio_ready) {
        const bool force_synth = opts.synth_midi || requested_soundfont.has_value();
        ctx->music_player = force_synth ? smashset::platform::create_sdl_midi_music_player()
                                        : smashset::platform::create_platform_music_player();
        if (requested_soundfont.has_value()) {
#ifdef __EMSCRIPTEN__
            const bool unlink_tmp =
                requested_soundfont->generic_string().starts_with("/tmp/");
#else
            constexpr bool unlink_tmp = false;
#endif
            if (!load_soundfont_file_into_player(
                    *ctx->music_player, *requested_soundfont, unlink_tmp)) {
                std::cout << "[smashset] Failed to load SoundFont '"
                          << requested_soundfont->string()
                          << "'; using built-in MIDI synth.\n";
            } else {
                std::cout << "[smashset] SoundFont loaded into TinySoundFont.\n";
            }
        }
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
        else if (ctx->music_player->name() == "SdlMidiMusicPlayer") {
            std::array<std::filesystem::path, 4> system_candidates = {
                discovered.writable_save_root.has_value()
                    ? (*discovered.writable_save_root / "GeneralUser-GS.sf2")
                    : std::filesystem::path{},
                std::filesystem::path("/usr/share/sounds/sf2/GeneralUser_GS.sf2"),
                std::filesystem::path("/usr/share/sounds/sf2/GeneralUser-GS.sf2"),
                std::filesystem::path("/usr/share/sounds/sf2/FluidR3_GM.sf2"),
            };
            std::error_code ec;
            for (const auto& cand : system_candidates) {
                if (!cand.empty() && std::filesystem::is_regular_file(cand, ec) &&
                    load_soundfont_file_into_player(*ctx->music_player, cand, false)) {
                    std::cout << "[smashset] Auto-loaded SoundFont: " << cand.string() << '\n';
                    break;
                }
            }
        }
#endif
        ctx->sound_player = smashset::platform::create_sdl_sound_player();
        if (discovered.source != nullptr && ctx->music_player->name() == "Win32MidiMusicPlayer") {
            // Overlap cold Win32 MCI/GS-synth initialization with engine asset & WAV loading.
            if (const auto title_midi = materialize_music_from_source(
                    *ctx, *discovered.source, smashset::MusicTrack::Title);
                title_midi.has_value()) {
                ctx->music_player->preload(*title_midi);
            }
        }
    } else {
        ctx->music_player = smashset::platform::create_null_music_player();
        ctx->sound_player = smashset::platform::create_null_sound_player();
    }

    const auto seed = opts.smoke_frames.has_value()
                          ? 0x534D5348U
                          : static_cast<std::uint32_t>(SDL_GetTicksNS() ^ 0x9E3779B9U);
    ctx->engine.set_save_data_available(discovered.writable_save_root.has_value() &&
                                        !opts.debug_mode && !opts.no_audio);
#ifdef __ANDROID__
    // Android uses system fullscreen and exposes the single-player VS option.
    ctx->engine.set_fullscreen_option_hidden(true);
    ctx->engine.set_vs_local_available(false);
    ctx->engine.set_key_conf_available(false);
#endif
    ctx->engine.init_with_source(std::move(discovered.source),
                                 discovered.writable_save_root,
                                 seed,
                                 smashset::decode_shift_jis_to_utf8);
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
    if (const auto exe_bytes = ctx->engine.read_asset_bytes("SmashSet.exe");
        exe_bytes.ok() && !exe_bytes.value().empty()) {
        if (auto icon = smashset::extract_pe_icon_from_bytes(exe_bytes.value());
            icon.ok() && icon.value().valid()) {
            if (SDL_Surface* icon_surface = SDL_CreateSurfaceFrom(
                    icon.value().width,
                    icon.value().height,
                    SDL_PIXELFORMAT_RGBA32,
                    icon.value().pixels.data(),
                    icon.value().width * static_cast<int>(sizeof(smashset::Color32)))) {
                (void)SDL_SetWindowIcon(ctx->window, icon_surface);
                SDL_DestroySurface(icon_surface);
            }
        }
    }
#endif
    ctx->text_renderer = opts.software_text ? std::make_unique<smashset::SoftwareTextRenderer>()
                                            : smashset::platform::create_platform_text_renderer();
    ctx->engine.set_text_renderer(ctx->text_renderer.get());
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
    if (!ctx->engine.assets_loaded()) {
        // The web and Android shells have their own onboarding; desktop builds explain where the game data goes.
        std::vector<std::string> help{
            "SmashSet game data not found",
            "SmashSet Forever needs your own copy of the original game.",
            "",
            "Put the original .zip (e.g. smash23.zip) next to this program.",
            "Or extract it here: the Data folder must sit next to this",
            "program or one subfolder down (e.g. smash23/Data).",
            "",
            "See the SmashSet Forever repository on GitHub for details.",
            "Then close this window and start the game again.",
        };
        for (const auto& line : help) {
            std::cout << "[smashset] " << line << '\n';
        }
        ctx->engine.set_missing_assets_message(std::move(help));
    }
#endif
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    // Fullscreen is owned by the host here (Web shell button / Android system UI): gray out OPTION -> Full Screen.
    ctx->engine.set_fullscreen_option_available(false);
    // ESC may be swallowed by the host fullscreen: BACKSPACE also goes back from OPTION / KEY CONF.
    ctx->engine.set_backspace_back_enabled(true);
#endif
    if (requested_lang.has_value()) {
        (void)ctx->engine.set_language_by_code(*requested_lang);
    }
    if (opts.debug_mode) {
        ctx->engine.enable_debug_mode(true);
    }
    if (opts.infinite_items) {
        ctx->engine.enable_infinite_items_mode(true);
    }
    sync_fullscreen_and_cursor(*ctx);

    if (discovered.writable_save_root.has_value()) {
        const auto save_dir = (*discovered.writable_save_root / "Save").make_preferred();
        std::cout << "[smashset] Save folder: " << save_dir.string() << '\n';
    }
    std::cout << "[smashset] Menu assets loaded: " << (ctx->engine.assets_loaded() ? "yes" : "no")
              << '\n';
    std::cout << "[smashset] Language: " << ctx->engine.localization().language_code() << " ("
              << ctx->engine.localization().language_display_name() << ", Original JA strings: "
              << ctx->engine.localization().original_japanese_count() << "/"
              << smashset::kOriginalJaStringRefs.size() << ", Text renderer: "
              << (ctx->text_renderer ? ctx->text_renderer->name() : "BitmapFont") << ")\n";
    if (ctx->engine.debug_mode()) {
        std::cout
            << "[smashset] Debug mode: enabled (in-memory unlock; disk saves disabled)\n";
    }
    if (ctx->engine.infinite_items_mode()) {
        std::cout << "[smashset] Infinite items cheat: enabled\n";
    }

    const std::size_t wav_count = preload_sound_effects(ctx->engine, *ctx->sound_player);
    const char* music_mode = "disabled";
    if (ctx->music_player->name() == "Win32MidiMusicPlayer") {
        music_mode = "native";
    } else if (ctx->music_player->has_soundfont()) {
        music_mode = "TinySoundFont SF2";
    } else if (ctx->music_player->name() == "SdlMidiMusicPlayer") {
        music_mode = "built-in synth";
    }
    std::cout << "[smashset] Music backend: " << ctx->music_player->name() << " (" << music_mode
              << "), SFX backend: " << ctx->sound_player->name() << " (" << wav_count
              << " WAVs loaded)\n";

    dispatch_audio_commands(*ctx);

    if (want_audio && audio_ready && ctx->music_player->name() == "Win32MidiMusicPlayer") {
        // Queue remaining MIDI tracks so subsequent scene/stage BGM changes avoid open stalls.
        for (std::size_t m = 1; m < smashset::kMusicTrackCount; ++m) {
            const auto track = static_cast<smashset::MusicTrack>(m);
            if (const auto path = resolve_or_materialize_music(*ctx, track); path.has_value()) {
                ctx->music_player->preload(*path);
            }
        }
    }

    const char* video_driver = SDL_GetCurrentVideoDriver();
    std::cout << "[smashset] SDL video driver: "
              << (video_driver != nullptr ? video_driver : "<unknown>") << '\n';

    const std::uint64_t now_ns = SDL_GetTicksNS();
    ctx->last_ticks_ns = now_ns;
    ctx->fps_window_start_ns = now_ns;
#ifdef __EMSCRIPTEN__
    g_emscripten_ctx = ctx.get();
    smashset_notify_web_ready(ctx->music_player && ctx->music_player->has_soundfont() ? 1 : 0);
#endif
    *appstate = ctx.release();
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event) {
    auto* ctx = static_cast<AppContext*>(appstate);
    if (ctx == nullptr || event == nullptr) {
        return SDL_APP_CONTINUE;
    }

    switch (event->type) {
        case SDL_EVENT_QUIT:
            ctx->input.quit_requested = true;
            return SDL_APP_SUCCESS;
        case SDL_EVENT_KEY_DOWN:
            if (const auto dik_code = sdl_scancode_to_dik(event->key.scancode)) {
                ctx->input.keys[*dik_code] = true;
            }
#ifdef __ANDROID__
            // A real keyboard is in use (the system Back key does not count).
            if (event->key.scancode != SDL_SCANCODE_AC_BACK) {
                ctx->touch_visible = false;
                ctx->touch.release_all();
            }
#endif
            break;
        case SDL_EVENT_KEY_UP:
            if (const auto dik_code = sdl_scancode_to_dik(event->key.scancode)) {
                ctx->input.keys[*dik_code] = false;
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (event->button.button == SDL_BUTTON_LEFT) {
                ctx->mouse_left_held = true;
                ctx->mouse_left_pending = true;
            } else if (event->button.button == SDL_BUTTON_RIGHT) {
                ctx->mouse_right_held = true;
                ctx->mouse_right_pending = true;
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event->button.button == SDL_BUTTON_LEFT) {
                ctx->mouse_left_held = false;
            } else if (event->button.button == SDL_BUTTON_RIGHT) {
                ctx->mouse_right_held = false;
            }
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
        case SDL_EVENT_GAMEPAD_REMOVED:
            ctx->gamepad_manager.handle_event(*event);
            break;
#ifdef __ANDROID__
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            // A physical controller is in use (built-in handheld controls are reported as a gamepad too).
            ctx->touch_visible = false;
            ctx->touch.release_all();
            break;
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED: {
            ctx->touch.set_time_ms(SDL_GetTicks());
            int out_w = 0;
            int out_h = 0;
            SDL_GetRenderOutputSize(ctx->renderer, &out_w, &out_h);
            const float x = event->tfinger.x * static_cast<float>(out_w);
            const float y = event->tfinger.y * static_cast<float>(out_h);
            const auto finger = static_cast<std::int64_t>(event->tfinger.fingerID);
            if (event->type == SDL_EVENT_FINGER_DOWN) {
                if (!ctx->touch_visible) {
                    ctx->touch_visible = true;  // first touch only brings the controls back
                    break;
                }
                ctx->touch.finger_down(finger, x, y);
            } else if (event->type == SDL_EVENT_FINGER_MOTION) {
                ctx->touch.finger_move(finger, x, y);
            } else {
                ctx->touch.finger_up(finger);
            }
            break;
        }
#endif
        case SDL_EVENT_WILL_ENTER_BACKGROUND:
        case SDL_EVENT_TERMINATING:
#ifdef __ANDROID__
            ctx->foreground = false;
            if (ctx->save_audio.state() == smashset::platform::SaveModemAudio::State::Sending ||
                ctx->save_audio.state() == smashset::platform::SaveModemAudio::State::Listening) {
                ctx->save_audio.cancel();
                ctx->savedata_notice = "Transfer stopped when the game went to background.";
            }
#endif
            // Mobile: the system may kill a backgrounded app without notice, so persist progress now.
            if (!ctx->smoke_frames.has_value()) {
                ctx->engine.flush_persistent_saves();
            }
            ctx->input.keys.fill(false);
#ifdef __ANDROID__
            ctx->touch.release_all();
#endif
            break;
        case SDL_EVENT_DID_ENTER_FOREGROUND:
#ifdef __ANDROID__
            ctx->foreground = true;
#endif
            // Do not replay the time spent in the background as a burst of simulation ticks.
            ctx->last_ticks_ns = SDL_GetTicksNS();
            ctx->accumulator_ns = 0;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
#ifdef __ANDROID__
            ctx->touch.release_all();
#endif
            ctx->input.keys.fill(false);
            ctx->mouse_left_held = false;
            ctx->mouse_right_held = false;
            ctx->mouse_left_pending = false;
            ctx->mouse_right_pending = false;
            break;
        default:
            break;
    }

    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void* appstate) {
    auto* ctx = static_cast<AppContext*>(appstate);
    if (ctx == nullptr) {
        return SDL_APP_FAILURE;
    }
    if (ctx->web_close_requested && !ctx->savedata_syncing) {
        return SDL_APP_SUCCESS;
    }

    const std::uint64_t now_ns = SDL_GetTicksNS();
    const std::uint64_t frame_delta_ns = std::min(now_ns - ctx->last_ticks_ns, kMaxFrameDeltaNs);
    ctx->last_ticks_ns = now_ns;
    ctx->accumulator_ns += frame_delta_ns;

    ctx->gamepad_manager.poll(ctx->input.pads);
#ifdef __ANDROID__
    ctx->touch.set_time_ms(SDL_GetTicks());
    {
        // The touch controls act as part of P1's pad.
        const smashset::PlayerPadInput t = ctx->touch.pad();
        smashset::PlayerPadInput& p1 = ctx->input.pads[0];
        p1.up = p1.up || t.up;
        p1.down = p1.down || t.down;
        p1.left = p1.left || t.left;
        p1.right = p1.right || t.right;
        p1.action = p1.action || t.action;
        p1.cancel = p1.cancel || t.cancel;
        p1.item_group_low = p1.item_group_low || t.item_group_low;
        p1.item_group_high = p1.item_group_high || t.item_group_high;
        // A physical controller keeps the web/desktop layout (A confirm, B back, LB/RB move the yellow
        // hotbar cursor, X/RT use or assign); touch alone picks Key Items with its item chords.
        p1.chord_items = !p1.connected;
    }
#endif

    const auto step_once = [&]() {
#ifdef __EMSCRIPTEN__
        const auto physical_pad = ctx->input.pads[0];
        auto& p1 = ctx->input.pads[0];
        const unsigned web_pad = ctx->web_pad_held | ctx->web_pad_pending;
        ctx->web_pad_pending = 0;
        p1.up |= (web_pad & 1U) != 0U;
        p1.down |= (web_pad & 2U) != 0U;
        p1.action |= (web_pad & 4U) != 0U;
        p1.cancel |= (web_pad & 8U) != 0U;
#endif
        ctx->input.mouse_left = ctx->mouse_left_held || ctx->mouse_left_pending;
        ctx->input.mouse_right = ctx->mouse_right_held || ctx->mouse_right_pending;
        ctx->engine.tick(ctx->input);
#ifdef __EMSCRIPTEN__
        ctx->input.pads[0] = physical_pad;
#endif
        ctx->mouse_left_pending = false;
        ctx->mouse_right_pending = false;
        dispatch_audio_commands(*ctx);
        if (ctx->engine.take_save_data_request() && !ctx->engine.debug_mode()) {
            ctx->savedata_open = true;
            ctx->savedata_notice.clear();
            ctx->savedata_volume_reminder = false;
            ctx->savedata_keys = savedata_controls(*ctx);
            ctx->music_player->pause();
            ctx->sound_player->stop_all();
        }
    };

    if (ctx->savedata_open && !ctx->input.quit_requested) {
        ctx->accumulator_ns = 0;
        update_savedata(*ctx);
    } else if (ctx->smoke_frames.has_value()) {
        // Step deterministically once per smoke frame regardless of host frame speed.
        step_once();
    } else {
        while (ctx->accumulator_ns >= kFixedStepNs) {
            step_once();
            ctx->accumulator_ns -= kFixedStepNs;
            if (ctx->engine.quit_requested() || ctx->savedata_open) {
                break;
            }
        }
    }

    sync_fullscreen_and_cursor(*ctx);

    if (ctx->engine.quit_requested()) {
        ctx->music_player->stop();
        ctx->sound_player->stop_all();
        return SDL_APP_SUCCESS;
    }

    ctx->engine.render();
    if (ctx->savedata_open) {
        render_savedata(*ctx);
    }
    ctx->music_player->update();

    const smashset::Framebuffer& fb = ctx->engine.framebuffer();
    const int pitch = fb.width() * static_cast<int>(sizeof(smashset::Color32));
    if (!SDL_UpdateTexture(ctx->texture, nullptr, fb.pixels().data(), pitch)) {
        SDL_Log("SDL_UpdateTexture failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    SDL_SetRenderDrawColor(ctx->renderer, 0, 0, 0, 255);
    SDL_RenderClear(ctx->renderer);
#ifdef __ANDROID__
    {
        // Letterbox by hand in output pixels, so the touch controls can be drawn in the side bands.
        int out_w = 0;
        int out_h = 0;
        SDL_GetRenderOutputSize(ctx->renderer, &out_w, &out_h);
        const float w = static_cast<float>(out_w);
        const float h = static_cast<float>(out_h);
        float pic_h = h;
        float pic_w = h * 4.0F / 3.0F;
        if (pic_w > w) {
            pic_w = w;
            pic_h = w * 3.0F / 4.0F;
        }
        const SDL_FRect dst{(w - pic_w) / 2.0F, (h - pic_h) / 2.0F, pic_w, pic_h};
        SDL_RenderTexture(ctx->renderer, ctx->texture, nullptr, &dst);
        float px_per_dp = SDL_GetWindowDisplayScale(ctx->window);
        if (px_per_dp <= 0.0F) {
            px_per_dp = 1.0F;
        }
        ctx->touch.set_layout(w, h, px_per_dp);
        if (ctx->touch_visible) {
            smashset::platform::SlotIconTextures icons{};
            if (ctx->touch.item_radial().has_value()) {
                for (std::size_t slot = 0; slot < icons.size(); ++slot) {
                    icons[slot] = icon_texture(*ctx, ctx->engine.key_item_slot_icon(slot));
                }
            }
            smashset::platform::render_touch_overlay(ctx->renderer, ctx->touch, icons);
        }
    }
#else
    SDL_RenderTexture(ctx->renderer, ctx->texture, nullptr, nullptr);
#endif
    SDL_RenderPresent(ctx->renderer);

    ++ctx->fps_window_frames;
    const std::uint64_t fps_elapsed_ns = SDL_GetTicksNS() - ctx->fps_window_start_ns;
    if (fps_elapsed_ns >= kNsPerSecond) {
        ctx->input.measured_fps = static_cast<std::uint32_t>(
            (static_cast<std::uint64_t>(ctx->fps_window_frames) * kNsPerSecond) / fps_elapsed_ns);
        ctx->fps_window_frames = 0;
        ctx->fps_window_start_ns = SDL_GetTicksNS();
    }

    ++ctx->rendered_frames;
    if (ctx->smoke_frames.has_value() && ctx->rendered_frames >= *ctx->smoke_frames) {
        std::cout << "[smashset] Smoke run complete: rendered " << ctx->rendered_frames
                  << " frames, hash=0x" << std::hex << std::setw(16) << std::setfill('0')
                  << fb.fnv1a_hash() << std::dec << '\n';
        return SDL_APP_SUCCESS;
    }

    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void* appstate, SDL_AppResult result) {
    (void)result;
    std::unique_ptr<AppContext> ctx(static_cast<AppContext*>(appstate));
    if (!ctx) {
        return;
    }

#ifdef __EMSCRIPTEN__
    if (g_emscripten_ctx == ctx.get()) {
        g_emscripten_ctx = nullptr;
    }
#endif

    if (!ctx->smoke_frames.has_value()) {
        ctx->engine.shutdown();
    }
    ctx->save_audio.cancel();
    if (ctx->applied_fullscreen) {
        SDL_ShowCursor();
    }
    ctx->gamepad_manager.shutdown();

    if (ctx->sound_player) {
        ctx->sound_player->stop_all();
    }
    ctx->sound_player.reset();
    if (ctx->music_player) {
        ctx->music_player->stop();
    }
    ctx->music_player.reset();
    if (!ctx->temp_midi_dir.empty()) {
        std::error_code ec;
        std::filesystem::remove_all(ctx->temp_midi_dir, ec);
    }
#ifdef __ANDROID__
    for (const auto& entry : ctx->icon_textures) {
        if (entry.second != nullptr) {
            SDL_DestroyTexture(entry.second);
        }
    }
#endif
    if (ctx->texture != nullptr) {
        SDL_DestroyTexture(ctx->texture);
    }
    if (ctx->renderer != nullptr) {
        SDL_DestroyRenderer(ctx->renderer);
    }
    if (ctx->window != nullptr) {
        SDL_DestroyWindow(ctx->window);
    }
#ifdef __EMSCRIPTEN__
    smashset_notify_web_exit();
#endif
}

#ifdef __EMSCRIPTEN__
extern "C" {

EMSCRIPTEN_KEEPALIVE void smashset_web_set_touch_pad(unsigned buttons) {
    if (g_emscripten_ctx != nullptr) {
        auto& ctx = *g_emscripten_ctx;
        ctx.web_pad_pending |= buttons & ~ctx.web_pad_held;
        ctx.web_pad_held = buttons;
    }
}

EMSCRIPTEN_KEEPALIVE void smashset_web_close_game() {
    if (g_emscripten_ctx != nullptr) {
        g_emscripten_ctx->web_close_requested = true;
    }
}

EMSCRIPTEN_KEEPALIVE void smashset_web_memory_card_synced(int ok, int reset) {
    if (g_emscripten_ctx != nullptr) {
        g_emscripten_ctx->savedata_syncing = false;
        if (ok && reset) {
            close_savedata(*g_emscripten_ctx);
            return;
        }
        if (reset) {
            g_emscripten_ctx->savedata_reset_at.reset();
        }
        g_emscripten_ctx->savedata_notice = ok ? "Memory Card restored." :
                                                "Browser storage failed. Try again.";
        g_emscripten_ctx->sound_player->play(ok ? smashset::SfxId::Pi : smashset::SfxId::Cat2);
    }
}

EMSCRIPTEN_KEEPALIVE int smashset_web_is_private_bundle() {
    return smashset::is_private_bundle_enabled() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE std::uint32_t smashset_web_get_tick_count() {
    if (g_emscripten_ctx == nullptr) {
        return 0U;
    }
    return static_cast<std::uint32_t>(g_emscripten_ctx->engine.tick_count());
}

EMSCRIPTEN_KEEPALIVE std::uint64_t smashset_web_get_frame_hash() {
    if (g_emscripten_ctx == nullptr) {
        return 0ULL;
    }
    return g_emscripten_ctx->engine.framebuffer().fnv1a_hash();
}

EMSCRIPTEN_KEEPALIVE void smashset_web_flush_saves() {
    if (g_emscripten_ctx == nullptr || g_emscripten_ctx->smoke_frames.has_value()) {
        return;
    }
    g_emscripten_ctx->engine.flush_persistent_saves();
}

EMSCRIPTEN_KEEPALIVE int smashset_web_load_soundfont_file(const char* path) {
    if (g_emscripten_ctx == nullptr || !g_emscripten_ctx->music_player || path == nullptr ||
        path[0] == '\0') {
        return 0;
    }
    const std::filesystem::path sf_path(path);
    if (!load_soundfont_file_into_player(*g_emscripten_ctx->music_player, sf_path, true)) {
        std::cout
            << "[smashset] Failed to load SoundFont into TinySoundFont; keeping built-in synth.\n";
        return 0;
    }
    std::cout << "[smashset] SoundFont loaded into TinySoundFont.\n";
    return 1;
}

EMSCRIPTEN_KEEPALIVE int smashset_web_has_soundfont() {
    if (g_emscripten_ctx == nullptr || !g_emscripten_ctx->music_player) {
        return 0;
    }
    return g_emscripten_ctx->music_player->has_soundfont() ? 1 : 0;
}

}  // extern "C"
#endif
