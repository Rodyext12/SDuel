// Navigation for bots: a grid over the match area that knows every place a player can stand (the ground, the
// tops of things, ramps, and under platforms), and A* paths across it.
#ifndef BB_WORLD_NAV_HPP
#define BB_WORLD_NAV_HPP

#include "../core/types.hpp"

struct NavPath {
    std::vector<Vector3> points;   // where to walk, in order (feet height)
    std::vector<char>    jump;     // jump[i]: you need to jump to get up to points[i]
    float                length = 0;
};

void    BuildNav();                                          // after the walls and ramps are set (BuildArena)
bool    NavReady();                                          // BuildNav has run for this map
bool    FindPath(Vector3 from, Vector3 to, NavPath& out);   // false if there's no way there
Vector3 NavSnap(Vector3 p);                                  // the nearest place you can stand to p
Vector3 NavRandomPoint(float x0, float z0, float x1, float z1, float minH = -1.f);   // somewhere you can stand in that area (minH: only high spots)

#endif
