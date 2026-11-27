#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <string_view>

#include "core/asset_locator.hpp"
#include "core/audio_events.hpp"
#include "core/engine.hpp"
#include "core/input.hpp"
#include "core/text_renderer.hpp"
#include "core/types.hpp"
#include "platform/audio/music_player.hpp"
#include "platform/audio/sound_player.hpp"
#include "platform/text/text_renderer_factory.hpp"
#include "translations/original_text_map.hpp"
#include "translations/text_keys.hpp"

namespace {

constexpr std::uint64_t kNsPerSecond = 1'000'000'000ULL;
constexpr std::uint64_t kFixedStepNs = kNsPerSecond / smashset::kFixedTickHz;
constexpr std::uint64_t kMaxFrameDeltaNs = 250'000'000ULL;

struct CliOptions {
    std::optional<std::filesystem::path> data_dir;
    std::optional<std::uint64_t> smoke_frames;
    std::optional<smashset::Language> lang;
    bool play_midi = false;
    bool no_audio = false;
    bool debug_mode = false;
    bool infinite_items = false;
};

struct AppContext {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    std::array<SDL_Gamepad*, 2> gamepads{nullptr, nullptr};

    smashset::Engine engine;
    smashset::InputState input;
    std::unique_ptr<smashset::platform::IMusicPlayer> music_player;
    std::unique_ptr<smashset::platform::ISoundPlayer> sound_player;
    std::unique_ptr<smashset::ITextRenderer> text_renderer;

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
};

[[nodiscard]] bool ascii_iequals(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        auto ca = static_cast<unsigned char>(a[i]);
        auto cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') {
            ca = static_cast<unsigned char>(ca + ('a' - 'A'));
        }
        if (cb >= 'A' && cb <= 'Z') {
            cb = static_cast<unsigned char>(cb + ('a' - 'A'));
        }
        if (ca != cb) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::optional<smashset::Language> parse_language_code(
    std::string_view code) noexcept {
    if (ascii_iequals(code, "ja") || ascii_iequals(code, "jp") ||
        ascii_iequals(code, "japanese")) {
        return smashset::Language::Japanese;
    }
    if (ascii_iequals(code, "en") || ascii_iequals(code, "english")) {
        return smashset::Language::English;
    }
    return std::nullopt;
}

[[nodiscard]] CliOptions parse_cli(int argc, char* argv[]) {
    CliOptions opts;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--data-dir" && i + 1 < argc) {
            opts.data_dir = std::filesystem::path(argv[++i]);
        } else if (arg == "--smoke-frames" && i + 1 < argc) {
            const std::string_view count_sv(argv[++i]);
            std::uint64_t parsed = 0;
            const auto [ptr, ec] =
                std::from_chars(count_sv.data(), count_sv.data() + count_sv.size(), parsed);
            if (ec == std::errc{} && ptr == count_sv.data() + count_sv.size()) {
                opts.smoke_frames = parsed;
            }
        } else if (arg == "--lang" && i + 1 < argc) {
            opts.lang = parse_language_code(argv[++i]);
        } else if (arg == "--play-midi") {
            opts.play_midi = true;
        } else if (arg == "--no-audio") {
            opts.no_audio = true;
        } else if (arg == "--debug") {
            opts.debug_mode = true;
        } else if (arg == "--infinite-items") {
            opts.infinite_items = true;
        }
    }
    return opts;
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
        default: return std::nullopt;
    }
}

void dispatch_audio_commands(AppContext& ctx) {
    for (const auto& cmd : ctx.engine.take_audio_commands()) {
        switch (cmd.type) {
            case smashset::AudioCommandType::PlayMusic: {
                const auto path =
                    ctx.engine.resolve_asset(smashset::music_track_relative_path(cmd.music_track));
                if (path.has_value()) {
                    ctx.music_player->play(*path, cmd.loop);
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

std::size_t preload_sound_effects(const smashset::Engine& engine,
                                  smashset::platform::ISoundPlayer& player) {
    if (!player.is_available()) {
        return 0;
    }
    std::size_t loaded = 0;
    for (std::size_t raw = smashset::kSfxMinId; raw <= smashset::kSfxMaxId; ++raw) {
        const auto id = static_cast<smashset::SfxId>(raw);
        const auto path = engine.resolve_asset(smashset::sfx_relative_path(id));
        if (path.has_value() && player.load(id, *path)) {
            ++loaded;
        }
    }
    return loaded;
}

void attach_gamepad(AppContext& ctx, SDL_JoystickID id) noexcept {
    for (SDL_Gamepad* existing : ctx.gamepads) {
        if (existing != nullptr && SDL_GetGamepadID(existing) == id) {
            return;
        }
    }
    for (SDL_Gamepad*& slot : ctx.gamepads) {
        if (slot == nullptr) {
            slot = SDL_OpenGamepad(id);
            return;
        }
    }
}

void detach_gamepad(AppContext& ctx, SDL_JoystickID id) noexcept {
    for (SDL_Gamepad*& slot : ctx.gamepads) {
        if (slot != nullptr && SDL_GetGamepadID(slot) == id) {
            SDL_CloseGamepad(slot);
            slot = nullptr;
            return;
        }
    }
}

void open_initial_gamepads(AppContext& ctx) noexcept {
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (ids == nullptr) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        attach_gamepad(ctx, ids[i]);
    }
    SDL_free(ids);
}

void close_all_gamepads(AppContext& ctx) noexcept {
    for (SDL_Gamepad*& slot : ctx.gamepads) {
        if (slot != nullptr) {
            SDL_CloseGamepad(slot);
            slot = nullptr;
        }
    }
}

void poll_gamepads(AppContext& ctx) noexcept {
    constexpr int kAxisDeadzone = 16000;
    for (std::size_t i = 0; i < ctx.gamepads.size(); ++i) {
        smashset::PlayerPadInput& pad = ctx.input.pads[i];
        pad = smashset::PlayerPadInput{};
        SDL_Gamepad* gp = ctx.gamepads[i];
        if (gp == nullptr) {
            continue;
        }
        const Sint16 lx = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTX);
        const Sint16 ly = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTY);
        pad.up = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_UP) || (ly < -kAxisDeadzone);
        pad.down = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_DOWN) || (ly > kAxisDeadzone);
        pad.left = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_LEFT) || (lx < -kAxisDeadzone);
        pad.right = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || (lx > kAxisDeadzone);
        pad.action = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_SOUTH) ||
                     SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_WEST) ||
                     SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_NORTH);
        pad.cancel = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_EAST) ||
                     SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_START) ||
                     SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_BACK);
    }
}

void render_loading_splash(SDL_Renderer* renderer) noexcept {
    if (renderer == nullptr) {
        return;
    }
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_SetRenderDrawColor(renderer, 0, 255, 0, 255);
    SDL_RenderDebugText(renderer, 264.0f, 236.0f, "Now Loading...");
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

}  // namespace

SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[]) {
    auto ctx = std::make_unique<AppContext>();

    const CliOptions opts = parse_cli(argc, argv);
    ctx->smoke_frames = opts.smoke_frames;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init(VIDEO) failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!SDL_CreateWindowAndRenderer("SmashSet Forever",
                                     smashset::kDefaultScreenWidth,
                                     smashset::kDefaultScreenHeight,
                                     SDL_WINDOW_RESIZABLE,
                                     &ctx->window,
                                     &ctx->renderer)) {
        SDL_Log("SDL_CreateWindowAndRenderer failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!SDL_SetRenderLogicalPresentation(ctx->renderer,
                                          smashset::kDefaultScreenWidth,
                                          smashset::kDefaultScreenHeight,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        SDL_Log("SDL_SetRenderLogicalPresentation failed: %s", SDL_GetError());
    }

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

    if (SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        open_initial_gamepads(*ctx);
    } else {
        SDL_Log("SDL gamepad unavailable (%s); continuing with keyboard.", SDL_GetError());
    }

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

    std::optional<smashset::Language> requested_lang = opts.lang;
    if (!requested_lang.has_value()) {
        if (const char* env_lang = SDL_getenv("SMASHSET_LANG");
            env_lang != nullptr && env_lang[0] != '\0') {
            requested_lang = parse_language_code(env_lang);
        }
    }

    const auto data_root = smashset::AssetLocator::discover_data_root(
        opts.data_dir, env_dir, std::filesystem::current_path());

    std::cout << "[smashset] Data root: "
              << (data_root.has_value() ? data_root->string() : "<not found; diagnostic mode>")
              << '\n';

    if (want_audio && audio_ready) {
        ctx->music_player = smashset::platform::create_platform_music_player();
        ctx->sound_player = smashset::platform::create_sdl_sound_player();
        if (data_root.has_value()) {
            // Overlap cold Win32 MCI/GS-synth initialization with engine asset & WAV loading.
            const smashset::AssetLocator early_locator(*data_root);
            if (const auto title_midi = early_locator.resolve(
                    smashset::music_track_relative_path(smashset::MusicTrack::Title));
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
    ctx->engine.init(data_root, seed, smashset::platform::decode_shift_jis_to_utf8);
    ctx->text_renderer = smashset::platform::create_platform_text_renderer();
    ctx->engine.set_text_renderer(ctx->text_renderer.get());
    if (requested_lang.has_value()) {
        ctx->engine.set_language(*requested_lang);
    }
    if (opts.debug_mode) {
        ctx->engine.enable_debug_mode(true);
    }
    if (opts.infinite_items) {
        ctx->engine.enable_infinite_items_mode(true);
    }
    sync_fullscreen_and_cursor(*ctx);

    std::cout << "[smashset] Menu assets loaded: " << (ctx->engine.assets_loaded() ? "yes" : "no")
              << '\n';
    std::cout << "[smashset] Language: "
              << (ctx->engine.language() == smashset::Language::Japanese ? "JA" : "EN")
              << " (Original JA strings: " << ctx->engine.localization().original_japanese_count()
              << "/" << smashset::kOriginalJaStringRefs.size()
              << ", Text renderer: "
              << (ctx->text_renderer ? ctx->text_renderer->name() : "BitmapFont") << ")\n";
    if (ctx->engine.debug_mode()) {
        std::cout
            << "[smashset] Debug mode: enabled (in-memory unlock; disk saves disabled)\n";
    }
    if (ctx->engine.infinite_items_mode()) {
        std::cout << "[smashset] Infinite items cheat: enabled\n";
    }

    const std::size_t wav_count = preload_sound_effects(ctx->engine, *ctx->sound_player);
    std::cout << "[smashset] Music backend: " << ctx->music_player->name()
              << ", SFX backend: " << ctx->sound_player->name() << " (" << wav_count
              << " WAVs loaded)\n";

    dispatch_audio_commands(*ctx);

    if (want_audio && audio_ready) {
        // Queue remaining MIDI tracks so subsequent scene/stage BGM changes avoid open stalls.
        for (std::size_t m = 1; m < smashset::kMusicTrackCount; ++m) {
            const auto track = static_cast<smashset::MusicTrack>(m);
            if (const auto path = ctx->engine.resolve_asset(
                    smashset::music_track_relative_path(track));
                path.has_value()) {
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
            attach_gamepad(*ctx, event->gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            detach_gamepad(*ctx, event->gdevice.which);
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

    const std::uint64_t now_ns = SDL_GetTicksNS();
    const std::uint64_t frame_delta_ns = std::min(now_ns - ctx->last_ticks_ns, kMaxFrameDeltaNs);
    ctx->last_ticks_ns = now_ns;
    ctx->accumulator_ns += frame_delta_ns;

    poll_gamepads(*ctx);

    const auto step_once = [&]() {
        ctx->input.mouse_left = ctx->mouse_left_held || ctx->mouse_left_pending;
        ctx->input.mouse_right = ctx->mouse_right_held || ctx->mouse_right_pending;
        ctx->engine.tick(ctx->input);
        ctx->mouse_left_pending = false;
        ctx->mouse_right_pending = false;
        dispatch_audio_commands(*ctx);
    };

    if (ctx->smoke_frames.has_value()) {
        // Step deterministically once per smoke frame regardless of host frame speed.
        step_once();
    } else {
        while (ctx->accumulator_ns >= kFixedStepNs) {
            step_once();
            ctx->accumulator_ns -= kFixedStepNs;
            if (ctx->engine.quit_requested()) {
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
    ctx->music_player->update();

    const smashset::Framebuffer& fb = ctx->engine.framebuffer();
    const int pitch = fb.width() * static_cast<int>(sizeof(smashset::Color32));
    if (!SDL_UpdateTexture(ctx->texture, nullptr, fb.pixels().data(), pitch)) {
        SDL_Log("SDL_UpdateTexture failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    SDL_SetRenderDrawColor(ctx->renderer, 0, 0, 0, 255);
    SDL_RenderClear(ctx->renderer);
    SDL_RenderTexture(ctx->renderer, ctx->texture, nullptr, nullptr);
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

    if (!ctx->smoke_frames.has_value()) {
        ctx->engine.shutdown();
    }
    if (ctx->applied_fullscreen) {
        SDL_ShowCursor();
    }
    close_all_gamepads(*ctx);

    if (ctx->sound_player) {
        ctx->sound_player->stop_all();
    }
    if (ctx->music_player) {
        ctx->music_player->stop();
    }
    if (ctx->texture != nullptr) {
        SDL_DestroyTexture(ctx->texture);
    }
    if (ctx->renderer != nullptr) {
        SDL_DestroyRenderer(ctx->renderer);
    }
    if (ctx->window != nullptr) {
        SDL_DestroyWindow(ctx->window);
    }
}
