// Maps: generated textures, themes, the arena and lobby layouts, and wall collision rays.
#ifndef BB_WORLD_WORLD_HPP
#define BB_WORLD_WORLD_HPP

#include "../core/types.hpp"

enum Mat { MAT_WALL, MAT_DARK, MAT_BAND, MAT_FLOOR, MAT_LOCKER, MAT_TRIM, MAT_LAMP, MAT_COUNT };

extern Color skyTop, skyBottom;

struct Box { BoundingBox bb; int mat; };

extern std::vector<Box> walls;

// A ramp: a solid wedge filling bb, rising from bb.min.y at one end to bb.max.y at the other.
enum RampDir { RAMP_UP_X, RAMP_DOWN_X, RAMP_UP_Z, RAMP_DOWN_Z };   // which way it climbs: +x, -x, +z, -z
struct Ramp { BoundingBox bb; int dir; };

extern std::vector<Ramp> ramps;

float RampHeight(const Ramp& r, float x, float z);   // the slope's height above (x, z), clamped to the ramp

extern std::vector<Box> decor;

extern float arenaX, arenaZ;   // half the size of the match area (set by the map being played)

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
float RayWalls(Ray r, float maxDist);   // walls and ramps

#endif
