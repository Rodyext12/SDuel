// The Tab menu: cases, inventory and settings.
#ifndef BB_UI_MENUS_HPP
#define BB_UI_MENUS_HPP

#include "../core/types.hpp"

// Each Menu* function draws its page and handles its buttons, every frame it's open. sw, sh: the screen size.
void DrawHubTabs(int sw);              // the dark backdrop, title, coins and the tab row of the Tab menu
void MenuCases(int sw, int sh);        // buying and opening cases
void MenuInventory(int sw, int sh);    // your skins and charms: equip, sell, trade codes
bool MenuCharmPickerOpen();   // choosing a charm for a rifle, so Esc/B closes that instead of the whole menu
void MenuSettings(int sw, bool inMatch = false);   // inMatch: hides things that would end the match
void MenuMatchSettings(int sw, int sh);             // Settings opened from the pause menu in a match
void MenuLobbyPause(int sw, int sh);                // Esc in the lobby: resume, menus, quit

#endif
