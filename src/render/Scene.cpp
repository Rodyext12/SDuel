// Draws the world and everyone in it.

#include "Scene.hpp"

#include "../game/Game.hpp"
#include "Characters.hpp"
#include "../world/Maps.hpp"
#include "../world/World.hpp"

void DrawWorld() {
    const bool lobby = game.screen == SCR_LOBBY, range = game.screen == SCR_RANGE;
    if (!lobby && !range && CurrentMap() >= 0) { DrawCurrentMap(); return; }   // a Blender map
    DrawFloor(lobby ? LOBBY_R : range ? 26.f : arenaX, lobby ? LOBBY_R : range ? 26.f : arenaZ);
    for (auto& w : walls)
        if (w.mat >= 0) DrawTexBox(w.bb, w.mat);
    for (auto& d : decor) DrawTexBox(d.bb, d.mat);
}

void DrawScene(const Camera3D& cam, int hide) {
    BeginMode3D(cam);
    DrawWorld();
    for (size_t i = 0; i < game.f.size(); i++)
        if ((int)i != hide) { DrawFighter(game.f[i]); }
    for (auto& t : game.tracers) { DrawLine3D(t.a, t.b, Fade(t.c, t.t / 0.35f)); }
    for (auto& t : game.tracers) { DrawSphere(t.b, 0.06f, Fade(t.c, t.t / 0.35f)); }
    EndMode3D();
}
