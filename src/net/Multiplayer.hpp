// Shared multiplayer pieces: message format, the games list, and the per-frame network update.
#ifndef BB_NET_MULTIPLAYER_HPP
#define BB_NET_MULTIPLAYER_HPP

#include "../core/types.hpp"
#include "../game/Fighter.hpp"
#include "net_transport.hpp"
#include "../skins/Skins.hpp"

// Every network message starts with one of these. C_ ones go from a guest (client) to the host, S_ ones from the
// host (server) to guests.
//   C_HELLO   "let me in": name and version          S_ROOM    who's in the room, the mode, and which one you are
//   C_STATE   my position, look and weapon            S_REJECT  you can't join, and why (full, wrong version...)
//   C_HIT     I hit someone (the host decides)        S_START   a match is starting: the fighters and teams
//   C_SHOT    I fired: draw my tracer for everyone    S_SNAP    the match state: every fighter, score, clock
//                                                     S_FEED    a kill for the kill feed
//                                                     S_TRACER  someone fired
//                                                     S_TOROOM  the match is over, back to the lobby
enum MsgType : uint8_t { C_HELLO = 1, C_STATE, C_HIT, C_SHOT, S_ROOM, S_REJECT, S_START, S_SNAP, S_FEED, S_TRACER, S_TOROOM,
                         C_LOBBY, S_LOBBY,    // walking around the lobby together
                         C_KILLCLIP, S_KILLCLIP,     // a killer's recording of a kill, for the victim's kill cam
                         C_LOADOUT, S_LOADOUT };     // what everyone has equipped, for the lobby's armory

// mira: bump this EVERY time a message changes, or two versions talk past each other and you lose a whole night. ask me how I know.
static const int NET_VERSION = 8;  // the message format. The full version check (game version + build) is in core/Version.hpp

// Writes a message: Wr w(S_FEED); w.u8(...); then send w.b. Rd reads one back in the same order.
// u8 = a byte, u32 = 4 bytes, f32 = a float, q8 = a 0..1 value squeezed into a byte, v3 = a Vector3,
// str = a short string (up to 200 characters).
struct Wr {
    std::vector<uint8_t> b;
    explicit Wr(uint8_t t) { b.push_back(t); }
    void u8(int v) { b.push_back((uint8_t)v); }
    void u32(uint32_t v) { for (int i = 0; i < 4; i++) u8((v >> (8 * i)) & 255); }
    void f32(float f) { uint32_t v; memcpy(&v, &f, 4); u32(v); }
    void q8(float f) { u8((int)roundf(Clamp(f, 0.f, 1.f) * 255)); }
    void v3(Vector3 v) { f32(v.x); f32(v.y); f32(v.z); }
    void str(const std::string& s) { int n = std::min<int>((int)s.size(), 200); u8(n); b.insert(b.end(), s.begin(), s.begin() + n); }
};

// Reading past the end, or a broken float, never crashes: it returns 0 and sets ok to false, so check ok
// before using what you read from someone else's message.
struct Rd {
    const std::vector<uint8_t>& b;
    size_t i = 1;      // the next byte to read (byte 0 is the MsgType)
    bool ok = true;
    explicit Rd(const std::vector<uint8_t>& d) : b(d) {}
    int u8() { if (i >= b.size()) { ok = false; return 0; } return b[i++]; }
    uint32_t u32() { uint32_t v = 0; for (int k = 0; k < 4; k++) v |= (uint32_t)u8() << (8 * k); return v; }
    float f32() { uint32_t v = u32(); float f; memcpy(&f, &v, 4); return std::isfinite(f) ? f : 0.f; }
    float q8() { return u8() / 255.f; }
    Vector3 v3() { Vector3 v; v.x = f32(); v.y = f32(); v.z = f32(); return v; }
    std::string str() { int n = u8(); std::string s; for (int k = 0; k < n; k++) s += (char)u8(); return s; }
};

// What a player has equipped: rifle and knife skins (cat -1 = the default) and the charm on the rifle (-1 = none).
// It's only for showing off in the lobby, so it carries just what's needed to draw them.
struct Loadout {
    Skin rifle{-1, 0, 0.f}, knife{-1, 0, 0.f};
    int charm = -1;
    const Skin* Rifle() const { return rifle.cat >= 0 ? &rifle : nullptr; }
    const Skin* Knife() const { return knife.cat >= 0 ? &knife : nullptr; }
};
bool    SameLoadout(const Loadout& a, const Loadout& b);
Loadout MyLoadout();                       // from your save file
void    PackLoadout(Wr& w, const Loadout& l);
Loadout ReadLoadout(Rd& r);                // checked: anything out of range becomes the default

// One person in an online game's room.
struct NetMember {
    int peer = 0;             // their connection id (0 = the host)
    std::string name;
    int fighter = -1;         // their fighter in game.f during a match, or -1
    float lastShot = -10, lastKnife = -10;   // host: when they last fired or swung (to catch impossible fire rates)
    Fighter avatar;           // where they are in the lobby (drawn smoothly from network updates)
    bool inLobby = false;     // walking around the lobby right now (not in the range, not still loading)
    float lobbySeen = -100;   // host: when we last heard where they are
    Loadout loadout;          // what they have equipped
    bool hasLoadout = false;  // false until their loadout arrives
};

struct NetState {
    int mode = 0;  // 0 offline, 1 hosting, 2 joined someone
    bool connected = false, inRoom = false, inMatch = false;
    float connectT = 0, sendT = 0, listT = 0, infoT = 0, helloT = 0;   // timers: connecting, sending, refreshing the list...
    std::vector<NetMember> members;  // host: everyone, you first. client: names, host first
    int perTeam = 1;                 // the mode being played (or about to be)
    bool ffa = false, bots = true, friendsOnly = false;
    int roomPerTeam = 1;             // the mode picked when the game was created: it sets how many can join
    bool roomFfa = false;
    int myIndex = 0;                 // client: my place in members
    int padIndex = -1;               // the pad everyone is standing on (counting down to a match), or -1
    float padT = 0, lobbySendT = 0;
    float loadoutT = 10;             // time since we last sent loadouts (starts high: send right away)
    bool loadoutDirty = true;        // host: send everyone's loadouts soon
    Loadout lastLoadout;             // client: the loadout we last told the host about
    int myFighter = 0;               // client: index of my fighter on the host
    uint32_t spawnId = 0, lastSpawnId = 0;   // goes up each round, so guests know to jump to their spawn
    float clock = 0;                         // the network clock, for timestamps on positions
    std::string status, rejectWhy;           // shown in the Multiplayer tab
    std::vector<transport::Found> games;  // the Join list: friends' games first, then public ones
};
extern NetState net;

// The parts of a fighter that travel over the network. Clients send their own, the host sends everyone's,
// and both use this same layout.
struct FState { Vector3 pos{}, vel{}; float yaw = 0, pitch = 0, eyeH = EYE_STAND; int flags = 0, weapon = 0; float scopeT = 0, swingT = 0, recoilT = 0, walkPhase = 0; };

bool        NetIsHost();                    // we're hosting an online game
bool        NetIsClient();                  // we joined someone else's game
int         NetCap();                       // how many players the room holds
std::string ModeName(int perTeam, bool ffa);   // "2V2", "FREE FOR ALL"
std::string PlayerName();                   // your name: the one in Settings, else your Steam name
int         MapIdx(int i);                  // guest: converts between the host's fighter order and ours (we're always game.f[0])

// Send to everyone in the room (host). reliable: guaranteed to arrive, in order (for events); unreliable is
// faster and fine for positions that are replaced a moment later. except: a peer to skip.
void        SendAll(const Wr& w, bool reliable, int except = -1);
void        NetSendKillClip(const Wr& w, int victimHost);   // host: to the victim's game; guest: to the host
void        PackFighter(Wr& w, const Fighter& f);    // write a fighter's FState
FState      ReadFighter(Rd& r);
void        ApplyLook(Fighter& f, const FState& s);  // copy everything but position and aim (those go through net/Interp)
void        NetLeave();                     // leave or close the online game and go back offline
void        NetUpdate(float dt);            // every frame: read messages, send ours, keep the games list fresh
int         PadAt(Vector3 pos);   // which lobby pad a position is on, or -1
int         PadCap(int pad);      // how many players fit that pad's mode

#endif
