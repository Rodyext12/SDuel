// The Multiplayer tab and the room screen.
#ifndef BB_UI_MULTIPLAYERMENU_HPP
#define BB_UI_MULTIPLAYERMENU_HPP

#include "../core/types.hpp"

void MenuMultiplayer(int sw, int sh);   // host a game, or pick one from the list to join
void MenuRoom(int sw, int sh);          // an online game's room: who's in it, invite friends, start, leave
bool MenuMultiplayerPopupOpen();  // the "with bots?" question is up, so Esc/B closes that instead of the whole menu

#endif
