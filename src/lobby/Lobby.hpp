// The lobby you walk around in, with its duel pads.
#ifndef SD_LOBBY_LOBBY_HPP
#define SD_LOBBY_LOBBY_HPP

#include "../core/types.hpp"

void UpdateLobby(float dt);
void DrawLobby3D(Camera3D& cam);
void DrawLobbyHUD(Camera3D& cam, int sw, int sh);

#endif
