// Maps: generated textures, themes, the arena and lobby layouts, and wall collision rays.
#ifndef SD_WORLD_WORLD_HPP
#define SD_WORLD_WORLD_HPP

#include "../core/types.hpp"

enum Mat { MAT_WALL, MAT_DARK, MAT_BAND, MAT_FLOOR, MAT_LOCKER, MAT_TRIM, MAT_LAMP, MAT_COUNT };

extern Color skyTop, skyBottom;

struct Box { BoundingBox bb; int mat; };

extern std::vector<Box> walls;

extern std::vector<Box> decor;

static const float ARENA_X = 15, ARENA_Z = 22;

struct Pad { Vector3 pos; const char* label; int perTeam; bool ffa; Color col; };

extern std::vector<Pad> pads;

static const float LOBBY_R = 11;

void  SetTheme(int t);
void  DrawTexBox(const BoundingBox& b, int mat);
void  DrawFloor(float hx, float hz);
void  DrawCubeS(Vector3 p, float w, float h, float l, Color c);
void  AddBox(Vector3 c, Vector3 size, int mat);
void  AddDecor(Vector3 mn, Vector3 mx, int mat);
void  WallTrim(float X, float Z);
void  BuildArena(int theme);
void  BuildLobby();
float RayWalls(Ray r, float maxDist);

#endif
