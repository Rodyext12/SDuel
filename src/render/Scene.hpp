// Draws the world and everyone in it.
#ifndef SD_RENDER_SCENE_HPP
#define SD_RENDER_SCENE_HPP

#include "../core/types.hpp"

void DrawWorld();
void DrawScene(const Camera3D& cam, bool skipLocal);

#endif
