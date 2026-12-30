// Turning keyboard, mouse and gamepad input into movement and attacks.
#ifndef BB_GAME_PLAYERINPUT_HPP
#define BB_GAME_PLAYERINPUT_HPP

#include "../core/types.hpp"
#include "Fighter.hpp"

// A controller stick with the deadzone applied (see profile.deadzone). Small movements, like a drifting
// stick, read as zero; past the deadzone the value starts again from 0 so aiming stays smooth.
Vector2 PadStick(bool right);
Vector2 PadStickRaw(bool right);   // the same stick with no deadzone (the settings page shows drift with it)

// Your input each frame, in this order: turning (mouse, right stick), moving (WASD, left stick, jump, crouch,
// slide) and weapons (fire, scope, knife, reload, swap, inspect). frozen: the freeze time, when you can only look.
void    PlayerLook(Fighter& p);
void    PlayerMove(Fighter& p, float dt, bool frozen);
void    PlayerCombat(Fighter& p, bool frozen);

#endif
