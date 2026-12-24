#include "Scene.hpp"
#include "../game/Game.hpp"
#include "Characters.hpp"
#include "../world/World.hpp"

void DrawWorld() {
    const bool lobby = game.screen == SCR_LOBBY, range = game.screen == SCR_RANGE;
    DrawFloor(lobby ? LOBBY_R : range ? 26.f : ARENA_X, lobby ? LOBBY_R : range ? 26.f : ARENA_Z);
    for (auto& w : walls) DrawTexBox(w.bb, w.mat);
    for (auto& d : decor) DrawTexBox(d.bb, d.mat);
}

void DrawScene(const Camera3D& cam, bool skipLocal) {
    BeginMode3D(cam);
    DrawWorld();
    for (size_t i = 0; i < game.f.size(); i++)
        if (!(skipLocal && i == 0)) { DrawFighter(game.f[i]); }
    for (auto& t : game.tracers) { DrawLine3D(t.a, t.b, Fade(t.c, t.t / 0.35f)); }
    for (auto& t : game.tracers) { DrawSphere(t.b, 0.06f, Fade(t.c, t.t / 0.35f)); }
    EndMode3D();
}
