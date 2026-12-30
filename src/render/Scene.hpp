// Draws the world and everyone in it.
#ifndef BB_RENDER_SCENE_HPP
#define BB_RENDER_SCENE_HPP

#include "../core/types.hpp"

// Clip planes for everything in the world (set once at startup).
static const double WORLD_NEAR = 0.08, WORLD_FAR = 1000.0;

void DrawWorld();   // the map (a Blender map, or the lobby / range / test arena walls) without players
void DrawScene(const Camera3D& cam, int hide = -1);   // hide: a player not to draw (whose eyes we see through)

#endif
