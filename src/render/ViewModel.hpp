// Your first-person gun and knife, and their animations.
#ifndef SD_RENDER_VIEWMODEL_HPP
#define SD_RENDER_VIEWMODEL_HPP

#include "../core/types.hpp"
#include "../game/Fighter.hpp"

// First-person animation state for the local player.
struct ViewAnim {
    Vector2 sway{}, charmAng{}, charmVel{};
    float prevStrafe = 0;
    float bobPhase = 0, inspectT = 0, muzzleT = 0, roll = 0, camRoll = 0, airLift = 0, punch = 0, fov = 78;
};
extern ViewAnim view;

void UpdateViewAnim(const Fighter& p, float dt);
void DrawViewModel(const Fighter& p);

#endif
