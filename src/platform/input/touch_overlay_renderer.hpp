#pragma once

#include <SDL3/SDL.h>

#include "core/touch_controls.hpp"

namespace smashset::platform {

/// Draws TouchControls with SDL3 render primitives, in output pixels, on top of the letterboxed
/// picture: translucent round buttons with simple language-neutral glyphs, plus the item radial
/// while an item button is held. Call it with logical presentation disabled.
void render_touch_overlay(SDL_Renderer* renderer, const TouchControls& controls);

}  // namespace smashset::platform
