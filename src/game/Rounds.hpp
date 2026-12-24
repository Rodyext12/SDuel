// Round flow: who won, the round clock, and the per-frame match update.
#ifndef SD_GAME_ROUNDS_HPP
#define SD_GAME_ROUNDS_HPP

#include "../core/types.hpp"

std::string ReasonText(int winner, int code);
void        UpdateMatch(float dt);

#endif
