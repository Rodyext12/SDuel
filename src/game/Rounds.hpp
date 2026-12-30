// Round flow: who won, the round clock, and the per-frame match update.
#ifndef BB_GAME_ROUNDS_HPP
#define BB_GAME_ROUNDS_HPP

#include "../core/types.hpp"

// Why the round ended, from your point of view ("YOUR TEAM WAS ELIMINATED"...). code: game.reasonCode.
std::string ReasonText(int winner, int code);

// The whole match, every frame: pause menu, your input, bots, combat, the round clock, who won the round,
// moving on to the next round and ending the match (after the last kill cam).
void        UpdateMatch(float dt);

#endif
