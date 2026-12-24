// Playing on someone else's server.
#ifndef SD_NET_CLIENT_HPP
#define SD_NET_CLIENT_HPP

#include "core/types.hpp"
#include "net/net_transport.hpp"

void NetJoin(const std::string& ip, uint32_t secret);
void NetClientHit(int victim, float dmg, bool head, const char* how);
void NetClientInterpolate(float dt);
void NetClientHandle(const transport::Event& e);

#endif
