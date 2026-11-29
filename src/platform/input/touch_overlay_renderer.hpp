#pragma once

#include <SDL3/SDL.h>

#include <array>

#include "core/touch_controls.hpp"

namespace smashset::platform {

/// Key Item icon textures for hotbar slots 1-8 (nullptr for an empty slot).
using SlotIconTextures = std::array<SDL_Texture*, 8>;

/// Draws TouchControls with SDL3 render primitives, in output pixels, on top of the letterboxed
/// picture: translucent round buttons with simple language-neutral glyphs (Back fills up from the
/// centre while it is held), plus the item radial with each slot's equipped Key Item icon while an
/// item button is held. Call it with logical presentation disabled.
void render_touch_overlay(SDL_Renderer* renderer,
                          const TouchControls& controls,
                          const SlotIconTextures& slot_icons);

}  // namespace smashset::platform
