// The blocky character models and their animations.
#ifndef BB_RENDER_CHARACTERS_HPP
#define BB_RENDER_CHARACTERS_HPP

#include "../core/types.hpp"
#include "../game/Fighter.hpp"

// Draws someone's blocky body in the world: pose (running, crouching, sliding, falling), team colours and
// their weapon. In first person your own body is skipped (see DrawScene's hide); your gun is render/ViewModel.
void DrawFighter(const Fighter& p);

#endif
