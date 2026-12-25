// The in-match HUD and the scope overlay.
#ifndef BB_UI_HUD_HPP
#define BB_UI_HUD_HPP

#include "../core/types.hpp"

extern RenderTexture2D scopeRT;

void DrawScopeOverlay(int sw, int sh, float a);
void DrawMatchHUD(int sw, int sh, float scopeA);

#endif
