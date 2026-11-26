#include "core/engine.hpp"

#include <array>
#include <cstdio>
#include <utility>

#include "core/bmp_loader.hpp"

namespace smashset {

namespace {

[[nodiscard]] std::optional<BmpImage> load_optional_bmp(const AssetLocator& locator,
                                                        std::string_view rel_path) {
    const auto resolved = locator.resolve(rel_path);
    if (!resolved.has_value()) {
        return std::nullopt;
    }
    auto img = load_bmp_from_file(*resolved);
    if (!img.ok()) {
        return std::nullopt;
    }
    return std::move(img.value());
}

void load_optional_font(const AssetLocator& locator, std::string_view rel_path, BitmapFont& out) {
    auto img = load_optional_bmp(locator, rel_path);
    if (img.has_value()) {
        out.load(std::move(*img));
    } else {
        out.reset();
    }
}

[[nodiscard]] MenuAssets load_menu_assets(const AssetLocator& locator) {
    MenuAssets assets;
    assets.title_logo = load_optional_bmp(locator, "Data/BMP/Title.bmp");
    assets.panel1 = load_optional_bmp(locator, "Data/BMP/Panel1.bmp");
    assets.panel2 = load_optional_bmp(locator, "Data/BMP/Panel2.bmp");
    assets.panel3 = load_optional_bmp(locator, "Data/BMP/Panel3.bmp");
    assets.window_bg = load_optional_bmp(locator, "Data/BMP/WindowBG.bmp");
    assets.window_h = load_optional_bmp(locator, "Data/BMP/WindowH.bmp");
    assets.window_v = load_optional_bmp(locator, "Data/BMP/WindowV.bmp");
    assets.win_corner = load_optional_bmp(locator, "Data/BMP/WinCorner.bmp");
    assets.bg_default = load_optional_bmp(locator, "Data/BMP/BG/BG_Default.bmp");

    for (std::size_t i = 0; i < assets.bg_tiles.size(); ++i) {
        char rel[32]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/BG/BG%03zu.bmp", i);
        assets.bg_tiles[i] = load_optional_bmp(locator, rel);
    }

    for (std::size_t i = 0; i < assets.menu_fonts.size(); ++i) {
        char rel[32]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/Font%zu.bmp", i + 1U);
        load_optional_font(locator, rel, assets.menu_fonts[i]);
    }
    load_optional_font(locator, "Data/BMP/FontMini.bmp", assets.mini_font);

    return assets;
}

}  // namespace

Engine::Engine() : framebuffer_(kDefaultScreenWidth, kDefaultScreenHeight) {}

void Engine::init(std::optional<std::filesystem::path> data_root,
                  std::uint32_t rng_seed,
                  Localization::ShiftJisDecoder sjis_decoder) {
    tick_count_ = 0;
    assets_loaded_ = false;
    locator_.reset();
    assets_ = MenuAssets{};
    game_data_ = default_game_data();
    ranking_ = default_ranking_data();
    key_config_ = default_key_config();
    localization_.reset();
    key_tracker_.reset();
    pending_audio_.clear();

    if (data_root.has_value()) {
        locator_.emplace(*data_root);
        assets_ = load_menu_assets(*locator_);
        assets_loaded_ = assets_.has_core_menu_assets();

        if (const auto path = locator_->resolve("Save/GameData.sav"); path.has_value()) {
            if (auto res = load_game_data_from_file(*path); res.ok()) {
                game_data_ = res.value();
            }
        }
        if (const auto path = locator_->resolve("Save/Ranking.sav"); path.has_value()) {
            if (auto res = load_ranking_data_from_file(*path); res.ok()) {
                ranking_ = res.value();
            }
        }
        if (const auto path = locator_->resolve("Save/KeyConf.sav"); path.has_value()) {
            if (auto res = load_key_config_from_file(*path); res.ok()) {
                key_config_ = res.value();
            }
        }
        if (const auto path = locator_->resolve("SmashSet.exe"); path.has_value()) {
            localization_.load_original_japanese_from_file(*path, sjis_decoder);
        }
    }

    session_.init(assets_, game_data_, localization_, rng_seed, pending_audio_);
}

void Engine::init_synthetic(MenuAssets assets,
                            GameData game_data,
                            RankingData ranking,
                            KeyConfig key_config,
                            std::uint32_t rng_seed,
                            Localization localization) {
    tick_count_ = 0;
    locator_.reset();
    assets_ = std::move(assets);
    assets_loaded_ = assets_.has_core_menu_assets();
    game_data_ = game_data;
    ranking_ = ranking;
    key_config_ = key_config;
    localization_ = std::move(localization);
    key_tracker_.reset();
    pending_audio_.clear();
    session_.init(assets_, game_data_, localization_, rng_seed, pending_audio_);
}

void Engine::tick(const InputState& input) {
    ++tick_count_;

    std::array<bool, kKeyboardKeyCount> raw_keys = input.keys;
    if (input.up) {
        raw_keys[key_config_.p1.up] = true;
    }
    if (input.down) {
        raw_keys[key_config_.p1.down] = true;
    }
    if (input.left) {
        raw_keys[key_config_.p1.left] = true;
    }
    if (input.right) {
        raw_keys[key_config_.p1.right] = true;
    }
    if (input.smash) {
        raw_keys[key_config_.p1.action[0]] = true;
    }
    if (input.confirm) {
        raw_keys[dik::kReturn] = true;
    }
    if (input.cancel) {
        raw_keys[dik::kEscape] = true;
    }

    key_tracker_.update(raw_keys);
    session_.tick(
        key_tracker_, key_config_, assets_, game_data_, ranking_, localization_, pending_audio_);
}

void Engine::render() {
    if (assets_loaded_) {
        session_.render(framebuffer_, assets_, game_data_, localization_, text_renderer_);
        return;
    }
    render_diagnostic_fallback();
}

void Engine::render_diagnostic_fallback() noexcept {
    // Deterministic diagnostic pattern when original assets are absent.
    framebuffer_.clear(Color32{16, 20, 32, 255});

    constexpr std::array<Color32, 8> kBars{{
        Color32{220, 220, 220, 255},
        Color32{220, 220, 40, 255},
        Color32{40, 220, 220, 255},
        Color32{40, 200, 60, 255},
        Color32{210, 50, 210, 255},
        Color32{210, 40, 40, 255},
        Color32{40, 60, 220, 255},
        Color32{24, 24, 28, 255},
    }};

    const std::int32_t bar_w = framebuffer_.width() / static_cast<std::int32_t>(kBars.size());
    for (std::size_t i = 0; i < kBars.size(); ++i) {
        framebuffer_.fill_rect(
            Rect{static_cast<std::int32_t>(i) * bar_w, 0, bar_w, 48}, kBars[i]);
    }

    const std::int32_t cell = 16;
    const std::int32_t shift = static_cast<std::int32_t>((tick_count_ / 4ULL) % 32ULL);
    for (std::int32_t y = 64; y < framebuffer_.height(); y += cell) {
        for (std::int32_t x = 0; x < framebuffer_.width(); x += cell) {
            const bool odd = (((x + shift) / cell + y / cell) % 2) != 0;
            const Color32 color = odd ? Color32{28, 36, 56, 255} : Color32{40, 52, 80, 255};
            framebuffer_.fill_rect(Rect{x, y, cell, cell}, color);
        }
    }
}

std::vector<AudioCommand> Engine::take_audio_commands() {
    std::vector<AudioCommand> out = std::move(pending_audio_);
    pending_audio_.clear();
    return out;
}

std::optional<std::filesystem::path> Engine::resolve_asset(std::string_view relative_path) const {
    if (!locator_.has_value()) {
        return std::nullopt;
    }
    return locator_->resolve(relative_path);
}

}  // namespace smashset
