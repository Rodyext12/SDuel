// Round flow: who won, the round clock, and the per-frame match update.
#ifndef BB_GAME_ROUNDS_HPP
#define BB_GAME_ROUNDS_HPP

#include "../core/types.hpp"

std::string ReasonText(int winner, int code);
void        UpdateMatch(float dt);

#endif
