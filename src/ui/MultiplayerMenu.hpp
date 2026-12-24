// The Multiplayer tab and the room screen.
#ifndef SD_UI_MULTIPLAYERMENU_HPP
#define SD_UI_MULTIPLAYERMENU_HPP

#include "../core/types.hpp"

void MenuMultiplayer(int sw, int sh);
void MenuRoom(int sw, int sh);
bool MenuMultiplayerPopupOpen();  // the "with bots?" question is up, so Esc/B closes that instead of the whole menu

#endif
