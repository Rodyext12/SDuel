// Small UI pieces: buttons, text boxes, centered text, skin previews.
#ifndef SD_UI_WIDGETS_HPP
#define SD_UI_WIDGETS_HPP

#include "../core/types.hpp"
#include "../skins/Skins.hpp"

extern int tbFocus;

void DrawSkinPreview(const Skin* s, int weapon, Rectangle r);
bool Button(Rectangle r, const char* text, bool enabled = true, Color base = {45, 50, 70, 255});
void DrawTextCentered(const char* t, int cx, int y, int fs, Color c);
void DrawSkinCard(const Skin& s, Rectangle r, bool selected, bool equipped);
void TextC(const char* t, float cx, float y, int fs, Color c, float spacing = -1);
bool TextBox(Rectangle r, std::string& s, int maxLen, int id, bool codeChars);

#endif
