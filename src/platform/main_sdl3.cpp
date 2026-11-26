#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "core/asset_locator.hpp"
#include "core/engine.hpp"
#include "core/types.hpp"
#include "platform/audio/music_player.hpp"

namespace {

constexpr std::uint64_t kNsPerSecond = 1'000'000'000ULL;
constexpr std::uint64_t kFixedStepNs = kNsPerSecond / smashset::kFixedTickHz;
constexpr std::uint64_t kMaxFrameDeltaNs = 250'000'000ULL;

struct CliOptions {
    std::optional<std::filesystem::path> data_dir;
    std::optional<std::uint64_t> smoke_frames;
    bool play_midi = false;
};

struct AppContext {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;

    smashset::Engine engine;
    smashset::InputState input;
    std::unique_ptr<smashset::platform::IMusicPlayer> music_player;

    std::uint64_t last_ticks_ns = 0;
    std::uint64_t accumulator_ns = 0;
    std::uint64_t rendered_frames = 0;
    std::optional<std::uint64_t> smoke_frames;
};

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
        } else if (arg == "--play-midi") {
            opts.play_midi = true;
        }
    }
    return opts;
}

void update_key_state(smashset::InputState& input, SDL_Scancode scancode, bool down) {
    switch (scancode) {
        case SDL_SCANCODE_UP:
        case SDL_SCANCODE_W:
            input.up = down;
            break;
        case SDL_SCANCODE_DOWN:
        case SDL_SCANCODE_S:
            input.down = down;
            break;
        case SDL_SCANCODE_LEFT:
        case SDL_SCANCODE_A:
            input.left = down;
            break;
        case SDL_SCANCODE_RIGHT:
        case SDL_SCANCODE_D:
            input.right = down;
            break;
        case SDL_SCANCODE_SPACE:
            input.smash = down;
            break;
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_KP_ENTER:
            input.confirm = down;
            break;
        case SDL_SCANCODE_ESCAPE:
            if (down) {
                input.cancel = true;
                input.quit_requested = true;
            } else {
                input.cancel = false;
            }
            break;
        default:
            break;
    }
}

}  // namespace

SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[]) {
    auto ctx = std::make_unique<AppContext>();

    const CliOptions opts = parse_cli(argc, argv);
    ctx->smoke_frames = opts.smoke_frames;

    std::optional<std::filesystem::path> env_dir;
    if (const char* env_val = SDL_getenv("SMASHSET_DATA_DIR");
        env_val != nullptr && env_val[0] != '\0') {
        env_dir = std::filesystem::path(env_val);
    }

    const auto data_root = smashset::AssetLocator::discover_data_root(
        opts.data_dir, env_dir, std::filesystem::current_path());

    std::cout << "[smashset] Data root: "
              << (data_root.has_value() ? data_root->string() : "<not found; diagnostic mode>")
              << '\n';

    ctx->engine.init(data_root);
    std::cout << "[smashset] POC assets loaded: " << (ctx->engine.assets_loaded() ? "yes" : "no")
              << '\n';

    if (opts.play_midi) {
        ctx->music_player = smashset::platform::create_platform_music_player();
    } else {
        ctx->music_player = smashset::platform::create_null_music_player();
    }
    std::cout << "[smashset] Music backend: " << ctx->music_player->name() << '\n';

    if (opts.play_midi) {
        if (const auto midi_path = ctx->engine.resolve_asset("Data/MIDI/Title.mid")) {
            const bool started = ctx->music_player->play(*midi_path, true);
            std::cout << "[smashset] MIDI Title.mid playback: " << (started ? "started" : "failed")
                      << '\n';
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!SDL_CreateWindowAndRenderer("SmashSet Forever - Phase 0 POC",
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

    const char* video_driver = SDL_GetCurrentVideoDriver();
    std::cout << "[smashset] SDL video driver: "
              << (video_driver != nullptr ? video_driver : "<unknown>") << '\n';

    ctx->last_ticks_ns = SDL_GetTicksNS();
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
            update_key_state(ctx->input, event->key.scancode, true);
            if (ctx->input.quit_requested) {
                return SDL_APP_SUCCESS;
            }
            break;
        case SDL_EVENT_KEY_UP:
            update_key_state(ctx->input, event->key.scancode, false);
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

    if (ctx->smoke_frames.has_value()) {
        // Step deterministically once per smoke frame regardless of host frame speed.
        ctx->engine.tick(ctx->input);
    } else {
        while (ctx->accumulator_ns >= kFixedStepNs) {
            ctx->engine.tick(ctx->input);
            ctx->accumulator_ns -= kFixedStepNs;
        }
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
