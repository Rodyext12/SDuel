// Running a server: the room, starting matches, and checking what players send.
#ifndef BB_NET_HOST_HPP
#define BB_NET_HOST_HPP

#include "../core/types.hpp"
#include "net_transport.hpp"

void NetHost(int perTeam, bool ffa, bool bots, bool friendsOnly);
void NetOnSpawnRound();
void NetHostStartMatch();                        // the mode in net.perTeam / net.ffa
void NetHostStartMatchMode(int perTeam, bool ffa);
void NetHostLobby(float dt);                     // lobby positions for everyone, and starting a match from a pad
void NetHostBackToRoom();
void NetHostSnapshot();
void NetOnKill(int victim, int attacker, int weapon, bool head);
void NetOnTracer(int shooter, Vector3 a, Vector3 b, Color);
void NetHostHandle(const transport::Event& e);

#endif
