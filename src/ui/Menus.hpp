// The Tab menu: cases, inventory and settings.
#ifndef BB_UI_MENUS_HPP
#define BB_UI_MENUS_HPP

#include "../core/types.hpp"

void DrawHubTabs(int sw);
void MenuCases(int sw, int sh);
void MenuInventory(int sw, int sh);
bool MenuCharmPickerOpen();   // choosing a charm for a rifle, so Esc/B closes that instead of the whole menu
void MenuSettings(int sw, bool inMatch = false);   // inMatch: hides things that would end the match
void MenuMatchSettings(int sw, int sh);             // Settings opened from the pause menu in a match
void MenuLobbyPause(int sw, int sh);

#endif
