// Turning keyboard, mouse and gamepad input into movement and attacks.
#ifndef SD_GAME_PLAYERINPUT_HPP
#define SD_GAME_PLAYERINPUT_HPP

#include "core/types.hpp"
#include "game/Fighter.hpp"

void PlayerLook(Fighter& p);
void PlayerMove(Fighter& p, float dt, bool frozen);
void PlayerCombat(Fighter& p, bool frozen);

#endif
