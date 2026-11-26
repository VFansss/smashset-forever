#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

#include "core/asset_locator.hpp"
#include "core/bmp_loader.hpp"
#include "core/framebuffer.hpp"
#include "core/types.hpp"

namespace smashset {

// Display, timing, and color-key constants verified from SmashSet.exe (0x0044185f, 0x00450437).
inline constexpr std::int32_t kDefaultScreenWidth = 640;
inline constexpr std::int32_t kDefaultScreenHeight = 480;
inline constexpr std::uint32_t kFixedTickHz = 60;
inline constexpr Color32 kDefaultColorKey{0, 0, 0, 255};

class Engine {
public:
    Engine();

    void init(std::optional<std::filesystem::path> data_root);
    void tick(const InputState& input);
    void render();

    [[nodiscard]] const Framebuffer& framebuffer() const noexcept { return framebuffer_; }
    [[nodiscard]] std::uint64_t tick_count() const noexcept { return tick_count_; }
    [[nodiscard]] bool assets_loaded() const noexcept { return assets_loaded_; }

    [[nodiscard]] std::optional<std::filesystem::path> resolve_asset(
        std::string_view relative_path) const;

private:
    Framebuffer framebuffer_;
    std::optional<AssetLocator> locator_;
    std::optional<BmpImage> bg_image_;
    std::optional<BmpImage> title_image_;
    std::uint64_t tick_count_ = 0;
    bool assets_loaded_ = false;
};

}  // namespace smashset
