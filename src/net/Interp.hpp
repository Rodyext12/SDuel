// Smooth movement for players controlled over the network (snapshot interpolation).
//
// Packets arrive 30 times a second, but never exactly on time. Instead of jumping to each new position,
// we keep the last few positions with the sender's timestamp and draw the player INTERP_DELAY seconds in
// the past, blending between the two positions around that moment. If packets stop for a moment, the
// player keeps moving in the same direction for a short while instead of freezing.
#ifndef BB_NET_INTERP_HPP
#define BB_NET_INTERP_HPP

#include "../game/Fighter.hpp"

static const float INTERP_DELAY = 0.1f;   // how far in the past other players are drawn (about 3 packets)
static const float INTERP_EXTRAP = 0.1f;  // how long to keep moving when packets are late

void    TrailClear(Fighter& f);                                               // forget the received positions
void    TrailSnap(Fighter& f, float t, Vector3 pos, float yaw, float pitch);  // jump straight there (spawns, teleports)
void    TrailAdd(Fighter& f, float t, Vector3 pos, float yaw, float pitch);   // a new position from the network
void    TrailStep(Fighter& f, float dt);                                      // move f.pos/yaw/pitch for this frame
Vector3 TrailNewest(const Fighter& f);                                        // latest received position (or f.pos)

#endif
