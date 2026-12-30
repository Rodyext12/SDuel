// The in-match HUD and the scope overlay.
#ifndef BB_UI_HUD_HPP
#define BB_UI_HUD_HPP

#include "../core/types.hpp"

// sw, sh: the screen size in pixels.
extern RenderTexture2D scopeRT;   // the zoomed view, drawn into this each frame and shown inside the scope lens

void DrawScopeOverlay(int sw, int sh, float a);    // the scope lens (a: how far the scope is up, 0..1)
void DrawMatchHUD(int sw, int sh, float scopeA);   // health, ammo, score, round clock, kill feed, banners, the kill cam overlay

#endif
