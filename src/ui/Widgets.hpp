// Small UI pieces: buttons, text boxes, centered text, skin previews.
#ifndef BB_UI_WIDGETS_HPP
#define BB_UI_WIDGETS_HPP

#include "../core/types.hpp"
#include "../skins/Skins.hpp"

extern int tbFocus;   // the id of the text box being typed in, or 0 for none

// --- Controller support for menus ---
// Every Button (and anything passed to UiPick) remembers where it was drawn. With a controller, the D-pad or
// left stick moves a highlight to the nearest one in that direction and A presses it. Moving the mouse
// switches back to mouse mode.
void UiBeginFrame();          // once per frame, before the game updates and draws menus
bool UiPadMode();             // the controller was used last, so the highlight is showing
bool UiBack();                // Esc, or B on a controller
bool UiTabLeft();             // LB on a controller
bool UiTabRight();            // RB on a controller
bool UiPick(Rectangle r);     // a clickable area that isn't a Button (skin cards): true when clicked or pressed with A
bool UiFocused(Rectangle r);  // the controller highlight is on this area

// Draws are immediate: call these every frame you want them on screen. Button and the others return true on
// the frame they're clicked (or pressed with A on a controller).
void DrawSkinPreview(const Skin* s, int weapon, Rectangle r);   // the weapon with that skin (nullptr = default), fitted into r
bool Button(Rectangle r, const char* text, bool enabled = true, Color base = {45, 50, 70, 255});
// A slider for v between lo and hi: drag or click it with the mouse, arrow keys while pointing at it, or highlight it
// with a controller and push left/right (padStep at a time). Snaps to step. True on the frames v changes.
bool Slider(Rectangle r, float& v, float lo, float hi, float step, float padStep);
bool SliderDragging();        // the mouse is holding a slider
void DrawTextCentered(const char* t, int cx, int y, int fs, Color c);    // plain text centred on cx (fs: font size)
void DrawSkinCard(const Skin& s, Rectangle r, bool selected, bool equipped);   // an inventory card: preview, name, condition
void DrawCharmCard(const Charm& c, Rectangle r, bool selected, const char* tag = nullptr);   // tag: a small note in the corner
void TextC(const char* t, float cx, float y, int fs, Color c, float spacing = -1);   // centred text with a dark outline, readable over the 3D view

// A text box editing s (up to maxLen characters). id: any unique number above 0, to know which box has focus.
// Letters, digits and _ are allowed; codeChars also allows - . : for trade codes. True when Enter is pressed in it.
bool TextBox(Rectangle r, std::string& s, int maxLen, int id, bool codeChars);

#endif
