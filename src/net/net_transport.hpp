// The low-level networking, built on Steam. Players find each other through Steam lobbies and send
// packets through Steam's relay network, so nobody has to open ports on their router and it works the
// same on one Wi-Fi or across the world. The game only ever sees this header; the Steam headers stay
// inside net_transport.cpp.
//
// While the game isn't on the Steam store it uses Valve's public test app (App ID 480, "Spacewar"),
// set by steam_appid.txt next to the .exe. Steam has to be running for multiplayer to work.
//
// Security:
//  - Steam encrypts and authenticates every packet, and every player is a real signed-in Steam account.
//  - The host only accepts packets from accounts that are in its lobby; anything else is dropped.
#ifndef BB_NET_NET_TRANSPORT_HPP
#define BB_NET_NET_TRANSPORT_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace transport {

// What Poll() hands back: someone connected, someone left (reason says why), or a message arrived (data).
enum EvType { EV_CONNECT = 1, EV_DISCONNECT, EV_DATA };
enum DiscReason { REASON_NONE = 0, REASON_HOST_LEFT, REASON_JOIN_FAILED, REASON_LOBBY_FULL, REASON_NOT_JOINABLE, REASON_NOT_OURS, REASON_TIMEOUT };
struct Event {
    EvType type;
    int peer;  // host: id of the client; client: always 0 (the host)
    std::vector<uint8_t> data;
    int reason = REASON_NONE;
};

// What a lobby shows in the games list.
struct LobbyInfo {
    std::string name, mode;
    int players = 0, cap = 0;
    bool busy = false;
    std::string version, build;  // the host's game version and build id (empty from copies made before the check)
};

struct Found {
    uint64_t id = 0;
    LobbyInfo info;
    bool fromFriend = false;  // a friend's game (shown even when it's friends-only)
    std::string friendName;
};

bool        Init();       // call before InitWindow so the Steam overlay can hook in
bool        Available();  // false if Steam wasn't running when the game started
void        Shutdown();   // at exit
std::string SteamName();  // your Steam display name (empty without Steam)

// Hosting. Creating the lobby takes a moment; HostState() says how it went.
enum HostStatus { HOST_IDLE = 0, HOST_CREATING, HOST_READY, HOST_FAILED };
bool Host(int maxPlayers, bool friendsOnly);
int  HostState();
void SetLobbyInfo(const LobbyInfo& info, bool joinable);
void InviteFriends();  // opens the Steam overlay's invite window

// Joining. EV_CONNECT arrives once we're in the lobby.
bool Connect(uint64_t lobbyId);

// The games list: public games plus games your friends are hosting.
void RefreshLobbies();
bool Searching();                      // a refresh is still running
void Lobbies(std::vector<Found>& out);  // the games found by the last refresh

// A lobby the player picked from Steam itself (friend's "Join Game", or accepting an invite).
uint64_t TakeJoinRequest();

// True while the Steam overlay (Shift+Tab, or the invite window) is open.
bool OverlayActive();

void Poll(std::vector<Event>& out);  // call every frame
void Send(int peer, const std::vector<uint8_t>& d, bool reliable);   // peer 0 = the host (from a guest)
void Kick(int peer);   // host: drop a player
void Close();          // leave or close the lobby
bool Active();         // hosting or joined right now

}  // namespace transport

#endif
