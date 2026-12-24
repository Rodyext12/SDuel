// The low-level networking: ENet for sending packets, UPnP for opening the router port, and Monocypher
// for encryption. It lives in its own file on purpose: ENet pulls in the Windows headers, which define
// things like DrawText and Rectangle that clash with raylib. The game only ever sees this header.
//
// Security:
//  - Every connection does an X25519 key exchange, mixed with the room's secret (part of the join code).
//  - Every packet after that is encrypted and authenticated with XChaCha20-Poly1305 (Monocypher),
//    numbered so old packets can't be replayed.
//  - Someone without the right code can't finish the handshake and is disconnected; addresses that keep
//    failing are blocked for a minute.
#ifndef SD_NET_NET_TRANSPORT_HPP
#define SD_NET_NET_TRANSPORT_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace transport {

enum EvType { EV_CONNECT = 1, EV_DISCONNECT, EV_DATA };
enum DiscReason { REASON_NONE = 0, REASON_BAD_CODE = 1 };
struct Event {
    EvType type;
    int peer;  // host: id of the client; client: always 0 (the server)
    std::vector<uint8_t> data;
    int reason = REASON_NONE;
};

bool Init();
void Shutdown();

uint32_t RandomSecret();  // new room secret (30 bits), from the OS's secure random generator

// Connections. EV_CONNECT is only reported once the encrypted handshake has succeeded.
bool Host(int port, int maxPeers, uint32_t secret);
bool Connect(const std::string& ip, int port, uint32_t secret);
void Poll(std::vector<Event>& out);  // call every frame
void Send(int peer, const std::vector<uint8_t>& d, bool reliable);
void Kick(int peer);
void Close();
bool Active();

// LAN discovery. The host gives two answers: one with the room secret for computers on its own
// local network, and one without it for anyone else.
bool DiscHostOpen(int port);
void DiscHostPoll(const std::string& localReply, const std::string& otherReply);
void DiscClientOpen();
void DiscClientQuery(int port);
struct Found { std::string ip; std::string text; };
void DiscClientPoll(std::vector<Found>& out);
void DiscClose();

// UPnP: ask the router to open the game port so friends over the internet can connect.
enum UpnpStatus { UPNP_IDLE = 0, UPNP_WORKING, UPNP_OK, UPNP_FAILED, UPNP_CGNAT };
void UpnpStart(int port);
int UpnpState();
std::string UpnpExternalIP();
void UpnpStop();

std::string LocalIP();
bool ValidIP(const std::string& ip);

}  // namespace transport

#endif
