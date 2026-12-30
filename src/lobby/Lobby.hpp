// The lobby you walk around in, with its duel pads.
#ifndef BB_LOBBY_LOBBY_HPP
#define BB_LOBBY_LOBBY_HPP

#include "../core/types.hpp"

void UpdateLobby(float dt);                         // walking around, the duel pads, the armory, online players
void DrawLobby3D(Camera3D& cam);                    // the room, pads, armory and other players
void DrawLobbyHUD(Camera3D& cam, int sw, int sh);   // pad labels, name tags, the armory label (sw, sh: screen size)

#endif
