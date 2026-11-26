#include "core/engine.hpp"

#include <array>

namespace smashset {

Engine::Engine() : framebuffer_(kDefaultScreenWidth, kDefaultScreenHeight) {}

void Engine::init(std::optional<std::filesystem::path> data_root) {
    tick_count_ = 0;
    assets_loaded_ = false;
    bg_image_.reset();
    title_image_.reset();
    locator_.reset();

    if (!data_root.has_value()) {
        return;
    }

    locator_.emplace(*data_root);

    const auto bg_path = locator_->resolve("Data/BMP/BG/BG000.bmp");
    const auto title_path = locator_->resolve("Data/BMP/Title.bmp");

    if (bg_path.has_value()) {
        if (auto bg = load_bmp_from_file(*bg_path); bg.ok()) {
            bg_image_ = std::move(bg.value());
        }
    }
    if (title_path.has_value()) {
        if (auto title = load_bmp_from_file(*title_path); title.ok()) {
            title_image_ = std::move(title.value());
        }
    }

    assets_loaded_ = bg_image_.has_value() && title_image_.has_value();
}

void Engine::tick(const InputState& input) {
    (void)input;
    ++tick_count_;
}

void Engine::render() {
    if (assets_loaded_) {
        framebuffer_.clear(Color32{0, 0, 0, 255});

        const std::int32_t tile_w = bg_image_->width;
        const std::int32_t tile_h = bg_image_->height;
        const std::int32_t offset_x =
            static_cast<std::int32_t>((tick_count_ / 2ULL) % static_cast<std::uint64_t>(tile_w));
        const std::int32_t offset_y =
            static_cast<std::int32_t>((tick_count_ / 3ULL) % static_cast<std::uint64_t>(tile_h));

        const Rect tile_rect{0, 0, tile_w, tile_h};
        for (std::int32_t y = -offset_y; y < framebuffer_.height(); y += tile_h) {
            for (std::int32_t x = -offset_x; x < framebuffer_.width(); x += tile_w) {
                framebuffer_.blit_image(*bg_image_, tile_rect, x, y, std::nullopt);
            }
        }

        const std::int32_t title_x = (framebuffer_.width() - title_image_->width) / 2;
        const std::int32_t title_y = (framebuffer_.height() - title_image_->height) / 2;
        framebuffer_.blit_image_color_key(*title_image_,
                                          Rect{0, 0, title_image_->width, title_image_->height},
                                          title_x,
                                          title_y,
                                          kDefaultColorKey);
        return;
    }

    // Deterministic diagnostic fallback when original assets are absent.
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
            Rect{static_cast<std::int32_t>(i) * bar_w, 0, bar_w, 48},
            kBars[i]);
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

std::optional<std::filesystem::path> Engine::resolve_asset(std::string_view relative_path) const {
    if (!locator_.has_value()) {
        return std::nullopt;
    }
    return locator_->resolve(relative_path);
}

}  // namespace smashset
