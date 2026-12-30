// The world: generated textures and themes, collision (walls, ramps and decor), the arena and lobby layouts,
// and wall collision rays. The Blender match maps themselves are in world/Maps.
#ifndef BB_WORLD_WORLD_HPP
#define BB_WORLD_WORLD_HPP

#include "../core/types.hpp"

// Surface materials. Their textures are generated in code (no image files) and change with the theme.
enum Mat { MAT_WALL, MAT_DARK, MAT_BAND, MAT_FLOOR, MAT_LOCKER, MAT_TRIM, MAT_LAMP, MAT_COUNT };

extern Color skyTop, skyBottom;   // the sky gradient

struct Box { BoundingBox bb; int mat; };   // a solid box; mat -1 = collision only (a Blender map's model draws it)

extern std::vector<Box> walls;   // everything solid: players collide with these and shots stop at them

// A ramp: a solid wedge filling bb, rising from bb.min.y at one end to bb.max.y at the other.
enum RampDir { RAMP_UP_X, RAMP_DOWN_X, RAMP_UP_Z, RAMP_DOWN_Z };   // which way it climbs: +x, -x, +z, -z
struct Ramp { BoundingBox bb; int dir; };

extern std::vector<Ramp> ramps;

float RampHeight(const Ramp& r, float x, float z);   // the slope's height above (x, z), clamped to the ramp

extern std::vector<Box> decor;   // drawn only, never collided with

extern float arenaX, arenaZ;   // half the size of the match area (set by the map being played)

// A duel pad in the lobby: stand on it to start that mode. perTeam 0 is the range sensitivity test.
struct Pad { Vector3 pos; const char* label; int perTeam; bool ffa; Color col; };

extern std::vector<Pad> pads;

static const float LOBBY_R = 11;   // half the width of the lobby room

void  SetTheme(int t);                                // switch every material's texture to theme t
void  DrawTexBox(const BoundingBox& b, int mat);      // a box with that material, shaded per face
void  DrawFloor(float hx, float hz);                  // the floor, from -hx..hx and -hz..hz
void  DrawCubeS(Vector3 p, float w, float h, float l, Color c);   // an untextured shaded cube centred on p
void  AddBox(Vector3 c, Vector3 size, int mat);       // add a solid box (centre and size) to walls
void  AddDecor(Vector3 mn, Vector3 mx, int mat);      // add a box (corners) to decor
void  WallTrim(float X, float Z);                     // the trim strips along the inside of the arena's outer walls
void  BuildArena(int round);                          // set up the walls for a round's map (the Blender maps take turns)
void  BuildLobby();                                   // set up the lobby room and its pads
float RayWalls(Ray r, float maxDist);   // walls and ramps

#endif
