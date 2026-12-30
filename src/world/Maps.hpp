// The match maps made in Blender (tools/blender/make_maps.py): the drawn model with its baked lighting, the
// scenery around it, and the collision boxes and spawn points that go with it.
#ifndef BB_WORLD_MAPS_HPP
#define BB_WORLD_MAPS_HPP

#include "../core/types.hpp"
#include "World.hpp"

struct MapSpawn { Vector3 pos; float yaw; };

struct GameMap {
    std::string key, name;
    float halfX = 15, halfZ = 22;
    Color skyTop{}, skyBottom{};
    std::vector<MapSpawn> spawns[2];     // Blue, Red
    std::vector<Vector3> ffaSpawns;
    std::vector<BoundingBox> boxes;      // collision
    std::vector<Ramp> ramps;
    Model model{}, backdrop{};
    Texture2D light{};
};

int             LoadMaps();              // loads every map in assets/maps; returns how many
void            UnloadMaps();
int             MapCount();
const GameMap&  GetMap(int i);           // map i, from 0 to MapCount() - 1
int             CurrentMap();            // the map being played, or -1 (lobby, range, or no map files)
void            SetCurrentMap(int i);    // -1 for none
void            DrawCurrentMap();        // its model with baked lighting, and the scenery around it

#endif
