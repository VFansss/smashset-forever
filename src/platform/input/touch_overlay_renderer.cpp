#include "platform/input/touch_overlay_renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>

namespace smashset::platform {
namespace {

constexpr int kCircleSegments = 40;
constexpr float kPi = 3.14159265358979F;

struct Rgba {
    Uint8 r;
    Uint8 g;
    Uint8 b;
    Uint8 a;
};

constexpr Rgba kFill{255, 255, 255, 40};
constexpr Rgba kFillPressed{255, 255, 255, 110};
constexpr Rgba kLine{255, 255, 255, 150};
constexpr Rgba kGlyph{255, 255, 255, 190};
constexpr Rgba kItemsLow{90, 200, 255, 200};   // cyan (Key Items in the original HUD)
constexpr Rgba kItemsHigh{240, 120, 220, 200};  // magenta
constexpr Rgba kSelected{255, 240, 80, 230};   // yellow, like the gamepad hotbar cursor

[[nodiscard]] SDL_FColor to_fcolor(Rgba c) noexcept {
    return SDL_FColor{static_cast<float>(c.r) / 255.0F, static_cast<float>(c.g) / 255.0F,
                      static_cast<float>(c.b) / 255.0F, static_cast<float>(c.a) / 255.0F};
}

void fill_circle(SDL_Renderer* r, float cx, float cy, float radius, Rgba color) {
    std::array<SDL_Vertex, kCircleSegments + 1> verts{};
    std::array<int, kCircleSegments * 3> indices{};
    const SDL_FColor fc = to_fcolor(color);
    verts[0] = SDL_Vertex{SDL_FPoint{cx, cy}, fc, SDL_FPoint{0.0F, 0.0F}};
    for (int i = 0; i < kCircleSegments; ++i) {
        const float a = 2.0F * kPi * static_cast<float>(i) / static_cast<float>(kCircleSegments);
        verts[static_cast<std::size_t>(i) + 1U] =
            SDL_Vertex{SDL_FPoint{cx + radius * std::cos(a), cy + radius * std::sin(a)}, fc,
                       SDL_FPoint{0.0F, 0.0F}};
        const auto base = static_cast<std::size_t>(i) * 3U;
        indices[base] = 0;
        indices[base + 1U] = i + 1;
        indices[base + 2U] = (i + 1) % kCircleSegments + 1;
    }
    SDL_RenderGeometry(r, nullptr, verts.data(), static_cast<int>(verts.size()), indices.data(),
                       static_cast<int>(indices.size()));
}

void stroke_circle(SDL_Renderer* r, float cx, float cy, float radius, float width, Rgba color) {
    // A ring as a triangle strip between two radii (lines are one pixel wide on most renderers).
    std::array<SDL_Vertex, kCircleSegments * 2> verts{};
    std::array<int, kCircleSegments * 6> indices{};
    const SDL_FColor fc = to_fcolor(color);
    for (int i = 0; i < kCircleSegments; ++i) {
        const float a = 2.0F * kPi * static_cast<float>(i) / static_cast<float>(kCircleSegments);
        const float c = std::cos(a);
        const float s = std::sin(a);
        const auto vi = static_cast<std::size_t>(i) * 2U;
        verts[vi] =
            SDL_Vertex{SDL_FPoint{cx + radius * c, cy + radius * s}, fc, SDL_FPoint{0.0F, 0.0F}};
        verts[vi + 1U] =
            SDL_Vertex{SDL_FPoint{cx + (radius - width) * c, cy + (radius - width) * s}, fc,
                       SDL_FPoint{0.0F, 0.0F}};
        const int o0 = i * 2;
        const int o1 = i * 2 + 1;
        const int n0 = ((i + 1) % kCircleSegments) * 2;
        const int n1 = n0 + 1;
        const auto ii = static_cast<std::size_t>(i) * 6U;
        indices[ii] = o0;
        indices[ii + 1U] = n0;
        indices[ii + 2U] = o1;
        indices[ii + 3U] = o1;
        indices[ii + 4U] = n0;
        indices[ii + 5U] = n1;
    }
    SDL_RenderGeometry(r, nullptr, verts.data(), static_cast<int>(verts.size()), indices.data(),
                       static_cast<int>(indices.size()));
}

void fill_triangle(SDL_Renderer* r, SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, Rgba color) {
    const SDL_FColor fc = to_fcolor(color);
    const std::array<SDL_Vertex, 3> verts{SDL_Vertex{a, fc, SDL_FPoint{0.0F, 0.0F}},
                                          SDL_Vertex{b, fc, SDL_FPoint{0.0F, 0.0F}},
                                          SDL_Vertex{c, fc, SDL_FPoint{0.0F, 0.0F}}};
    SDL_RenderGeometry(r, nullptr, verts.data(), 3, nullptr, 0);
}

/// Thick line as a quad.
void thick_line(SDL_Renderer* r, SDL_FPoint a, SDL_FPoint b, float width, Rgba color) {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float len = std::hypot(dx, dy);
    if (len <= 0.0F) {
        return;
    }
    const float nx = -dy / len * width / 2.0F;
    const float ny = dx / len * width / 2.0F;
    const SDL_FPoint p0{a.x + nx, a.y + ny};
    const SDL_FPoint p1{a.x - nx, a.y - ny};
    const SDL_FPoint p2{b.x - nx, b.y - ny};
    const SDL_FPoint p3{b.x + nx, b.y + ny};
    fill_triangle(r, p0, p1, p2, color);
    fill_triangle(r, p0, p2, p3, color);
}

/// Centered SDL debug text (8x8 glyphs), scaled to `height` pixels.
void draw_text(SDL_Renderer* r, std::string_view text, float cx, float cy, float height,
               Rgba color) {
    const float scale = std::max(1.0F, std::floor(height / 8.0F));
    SDL_SetRenderScale(r, scale, scale);
    SDL_SetRenderDrawColor(r, color.r, color.g, color.b, color.a);
    const float w = static_cast<float>(text.size()) * 8.0F;
    const std::string label(text);
    SDL_RenderDebugText(r, cx / scale - w / 2.0F, cy / scale - 4.0F, label.c_str());
    SDL_SetRenderScale(r, 1.0F, 1.0F);
}

void draw_glyph(SDL_Renderer* r, const TouchControls::ButtonVisual& b) {
    const float g = b.radius * 0.42F;
    const float stroke = std::max(3.0F, b.radius * 0.12F);
    switch (b.button) {
    case TouchControls::Button::Up:
        fill_triangle(r, {b.cx, b.cy - g}, {b.cx - g, b.cy + g * 0.6F}, {b.cx + g, b.cy + g * 0.6F},
                      kGlyph);
        break;
    case TouchControls::Button::Down:
        fill_triangle(r, {b.cx, b.cy + g}, {b.cx + g, b.cy - g * 0.6F}, {b.cx - g, b.cy - g * 0.6F},
                      kGlyph);
        break;
    case TouchControls::Button::Forward:
        // Forward: confirm in menus, aim sight in game.
        fill_triangle(r, {b.cx + g, b.cy}, {b.cx - g * 0.6F, b.cy - g}, {b.cx - g * 0.6F, b.cy + g},
                      kGlyph);
        break;
    case TouchControls::Button::Back:
        // Back: return in menus, pause menu in game.
        thick_line(r, {b.cx - g * 0.75F, b.cy - g * 0.75F}, {b.cx + g * 0.75F, b.cy + g * 0.75F},
                   stroke, kGlyph);
        thick_line(r, {b.cx + g * 0.75F, b.cy - g * 0.75F}, {b.cx - g * 0.75F, b.cy + g * 0.75F},
                   stroke, kGlyph);
        // Back acts only after a short hold: say so right under the button.
        draw_text(r, "HOLD", b.cx, b.cy + b.radius * 1.28F, b.radius * 0.26F, kLine);
        break;
    case TouchControls::Button::ItemsLow:
        draw_text(r, "1-4", b.cx, b.cy, b.radius * 0.45F, kItemsLow);
        break;
    case TouchControls::Button::ItemsHigh:
        draw_text(r, "5-8", b.cx, b.cy, b.radius * 0.45F, kItemsHigh);
        break;
    }
}

}  // namespace

void render_touch_overlay(SDL_Renderer* renderer,
                          const TouchControls& controls,
                          const SlotIconTextures& slot_icons) {
    if (renderer == nullptr) {
        return;
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    for (const auto& b : controls.buttons()) {
        const bool hold_button = b.button == TouchControls::Button::Back;
        fill_circle(renderer, b.cx, b.cy, b.radius, b.pressed && !hold_button ? kFillPressed : kFill);
        if (hold_button && b.hold_progress > 0.0F) {
            // Hold to act: the button fills from the centre outwards, then flashes full when it fires.
            const bool fired = b.hold_progress >= 1.0F;
            fill_circle(renderer, b.cx, b.cy, b.radius * b.hold_progress,
                        fired ? Rgba{255, 255, 255, 170} : kFillPressed);
        }
        stroke_circle(renderer, b.cx, b.cy, b.radius, std::max(2.0F, b.radius * 0.06F), kLine);
        draw_glyph(renderer, b);
    }

    if (const auto radial = controls.item_radial(); radial.has_value()) {
        // Four slots around the held button, in slot order: Down, Right, Up, Left (counterclockwise
        // from the bottom, matching TouchControls::Direction).
        constexpr std::array<std::array<float, 2>, 4> kOffsets{
            {{0.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, -1.0F}, {-1.0F, 0.0F}}};
        const int first_slot = radial->high_group ? 5 : 1;
        const float slot_radius = radial->radius * 0.32F;
        for (std::size_t i = 0; i < kOffsets.size(); ++i) {
            const float sx = radial->cx + kOffsets[i][0] * radial->radius;
            const float sy = radial->cy + kOffsets[i][1] * radial->radius;
            const bool selected =
                radial->selected.has_value() && static_cast<std::size_t>(*radial->selected) == i;
            fill_circle(renderer, sx, sy, slot_radius,
                        selected ? Rgba{0, 0, 0, 200} : Rgba{0, 0, 0, 140});
            stroke_circle(renderer, sx, sy, slot_radius, std::max(2.0F, slot_radius * 0.12F),
                          selected ? kSelected : (radial->high_group ? kItemsHigh : kItemsLow));
            const char digit[2] = {static_cast<char>('0' + first_slot + static_cast<int>(i)), '\0'};
            const std::size_t slot_index = static_cast<std::size_t>(first_slot - 1) + i;
            if (SDL_Texture* icon = slot_icons[slot_index]; icon != nullptr) {
                // The equipped Key Item's own icon, with the slot number as a small corner badge.
                const float side = slot_radius * 1.3F;
                const SDL_FRect dst{sx - side / 2.0F, sy - side / 2.0F, side, side};
                SDL_RenderTexture(renderer, icon, nullptr, &dst);
                draw_text(renderer, digit, sx - slot_radius * 0.72F, sy - slot_radius * 0.72F,
                          slot_radius * 0.5F, selected ? kSelected : kGlyph);
            } else {
                draw_text(renderer, digit, sx, sy, slot_radius * 0.9F, selected ? kSelected : kGlyph);
            }
        }
    }
}

}  // namespace smashset::platform
