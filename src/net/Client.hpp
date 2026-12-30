// Playing on someone else's server.
#ifndef BB_NET_CLIENT_HPP
#define BB_NET_CLIENT_HPP

#include "../core/types.hpp"
#include "net_transport.hpp"

void NetJoin(uint64_t lobbyId, const std::string& label);             // join a game from the list (label: shown while connecting)
void NetClientHit(int victim, float dmg, bool head, const char* how);  // tell the host we hit someone; it decides the damage
void NetClientInterpolate(float dt);                                   // move the other players smoothly between snapshots
void NetClientHandle(const transport::Event& e);                       // a message from the host (see MsgType)

#endif
