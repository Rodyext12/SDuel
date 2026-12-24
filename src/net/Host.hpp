// Running a server: the room, starting matches, and checking what players send.
#ifndef SD_NET_HOST_HPP
#define SD_NET_HOST_HPP

#include "core/types.hpp"
#include "net/net_transport.hpp"

void NetHost(int perTeam, bool ffa, bool bots, bool friendsOnly);
void NetOnSpawnRound();
void NetHostStartMatch();
void NetHostBackToRoom();
void NetHostSnapshot();
void NetOnKill(int victim, int attacker, int weapon, bool head);
void NetOnTracer(int shooter, Vector3 a, Vector3 b, Color);
void NetHostHandle(const transport::Event& e);

#endif
