// Bot AI.
#ifndef BB_GAME_BOTS_HPP
#define BB_GAME_BOTS_HPP

#include "../core/types.hpp"

// Runs bot game.f[id] for one frame: picks a target, walks its path (world/Nav), aims, shoots or knifes.
// frozen: the freeze time before a round, when nobody may move yet.
void UpdateBot(int id, float dt, bool frozen);

#endif
