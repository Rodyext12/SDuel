// The in-match HUD and the scope overlay.
#ifndef SD_UI_HUD_HPP
#define SD_UI_HUD_HPP

#include "../core/types.hpp"

extern RenderTexture2D scopeRT;

void DrawScopeOverlay(int sw, int sh, float a);
void DrawMatchHUD(int sw, int sh, float scopeA);

#endif
