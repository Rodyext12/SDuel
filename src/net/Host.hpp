// Running a server: the room, starting matches, and checking what players send.
#ifndef BB_NET_HOST_HPP
#define BB_NET_HOST_HPP

#include "../core/types.hpp"
#include "net_transport.hpp"

void NetHost(int perTeam, bool ffa, bool bots, bool friendsOnly);   // create a game (a Steam lobby) others can join
void NetOnSpawnRound();                          // a new round started: everyone jumps to their spawn instead of sliding there
void NetHostStartMatch();                        // the mode in net.perTeam / net.ffa
void NetHostStartMatchMode(int perTeam, bool ffa);   // set the mode, then start (from a lobby pad, or the room's Start button)
void NetHostLobby(float dt);                     // lobby positions for everyone, and starting a match from a pad
void NetHostBackToRoom();                        // the match is over: everyone back to the lobby
void NetHostSnapshot();                          // send everyone the match state (30 times a second)
void NetOnKill(int victim, int attacker, int weapon, bool head);   // add a kill to everyone's kill feed
void NetOnTracer(int shooter, Vector3 a, Vector3 b, Color);        // show a shot to everyone (a guest sends its own to the host)
void NetHostHandle(const transport::Event& e);   // a message from a player: checked before anything is believed

#endif
