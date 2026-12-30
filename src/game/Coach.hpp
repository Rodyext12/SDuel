// The sensitivity coach that watches your flicks during real matches.
#ifndef BB_GAME_COACH_HPP
#define BB_GAME_COACH_HPP

#include "../core/types.hpp"
#include "Fighter.hpp"

// Call every frame of a match. Watches each fast mouse flick and, when the mouse settles, compares how far you
// turned with how far the nearest enemy head was: the results end up in profile.sensSamples (see CoachResult).
void CoachUpdate(const Fighter& me, float dt);

#endif
