// Your first-person gun and knife, and their animations.
#ifndef BB_RENDER_VIEWMODEL_HPP
#define BB_RENDER_VIEWMODEL_HPP

#include "../core/types.hpp"
#include "../game/Fighter.hpp"

// First-person animation state for the local player.
// sway: the gun lagging behind when you turn. charm*: the charm swinging. bob: walking bob. inspect: the
// F inspect animation. muzzle: the flash. roll / camRoll: tilting when strafing. punch: recoil kick. fov: degrees.
struct ViewAnim {
    Vector2 sway{}, charmAng{}, charmVel{};
    float prevStrafe = 0;
    float bobPhase = 0, inspectT = 0, muzzleT = 0, roll = 0, camRoll = 0, airLift = 0, punch = 0, fov = 78;
};
extern ViewAnim view;

void UpdateViewAnim(const Fighter& p, float dt);   // every frame, before drawing
void DrawViewModel(const Fighter& p, bool yours = true);   // yours = false: someone else's gun (kill cam): no skin or charm

#endif
