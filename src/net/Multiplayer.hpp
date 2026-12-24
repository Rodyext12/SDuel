// Shared multiplayer pieces: message format, join codes, and the per-frame network update.
#ifndef SD_NET_MULTIPLAYER_HPP
#define SD_NET_MULTIPLAYER_HPP

#include "core/types.hpp"
#include "game/Fighter.hpp"

enum MsgType : uint8_t { C_HELLO = 1, C_STATE, C_HIT, C_SHOT, S_ROOM, S_REJECT, S_START, S_SNAP, S_FEED, S_TRACER, S_TOROOM };

static const int NET_PORT = 27015, DISC_PORT = 27016, NET_VERSION = 2;

struct Wr {
    std::vector<uint8_t> b;
    explicit Wr(uint8_t t) { b.push_back(t); }
    void u8(int v) { b.push_back((uint8_t)v); }
    void u32(uint32_t v) { for (int i = 0; i < 4; i++) u8((v >> (8 * i)) & 255); }
    void f32(float f) { uint32_t v; memcpy(&v, &f, 4); u32(v); }
    void q8(float f) { u8((int)roundf(Clamp(f, 0.f, 1.f) * 255)); }
    void v3(Vector3 v) { f32(v.x); f32(v.y); f32(v.z); }
    void str(const std::string& s) { int n = std::min<int>((int)s.size(), 40); u8(n); b.insert(b.end(), s.begin(), s.begin() + n); }
};

struct Rd {
    const std::vector<uint8_t>& b;
    size_t i = 1;
    bool ok = true;
    explicit Rd(const std::vector<uint8_t>& d) : b(d) {}
    int u8() { if (i >= b.size()) { ok = false; return 0; } return b[i++]; }
    uint32_t u32() { uint32_t v = 0; for (int k = 0; k < 4; k++) v |= (uint32_t)u8() << (8 * k); return v; }
    float f32() { uint32_t v = u32(); float f; memcpy(&f, &v, 4); return std::isfinite(f) ? f : 0.f; }
    float q8() { return u8() / 255.f; }
    Vector3 v3() { Vector3 v; v.x = f32(); v.y = f32(); v.z = f32(); return v; }
    std::string str() { int n = u8(); std::string s; for (int k = 0; k < n; k++) s += (char)u8(); return s; }
};

struct NetMember { int peer = 0; std::string name; int fighter = -1; float lastShot = -10, lastKnife = -10; };

struct LanGame { std::string ip, name, mode; int players = 0, cap = 0; bool busy = false; float age = 0; int64_t secret = -1; };

struct NetState {
    int mode = 0;  // 0 offline, 1 hosting, 2 joined someone
    bool connected = false, inRoom = false, inMatch = false;
    float connectT = 0, sendT = 0, discT = 0, ipT = 0;
    std::vector<NetMember> members;  // host: everyone, you first. client: names, host first
    int perTeam = 1;
    bool ffa = false, bots = true;
    int myFighter = 0;               // client: index of my fighter on the host
    uint32_t spawnId = 0, lastSpawnId = 0;
    uint32_t secret = 0;  // room secret, part of the join code; new for every server
    float clock = 0;
    std::string status, rejectWhy, lanIP;
    std::vector<LanGame> lan;
};
extern NetState net;

// The parts of a fighter that travel over the network. Clients send their own, the host sends everyone's,
// and both use this same layout.
struct FState { Vector3 pos{}, vel{}; float yaw = 0, pitch = 0, eyeH = EYE_STAND; int flags = 0, weapon = 0; float scopeT = 0, swingT = 0, recoilT = 0, walkPhase = 0; };

bool NetIsHost();
bool NetIsClient();
int NetCap();
std::string ModeName(int perTeam, bool ffa);
std::string PlayerName();
int MapIdx(int i);
std::string MakeCode(const std::string& ip, uint32_t secret);
bool ParseCode(const std::string& in, std::string& ip, uint32_t& secret);
void SendAll(const Wr& w, bool reliable, int except = -1);
void PackFighter(Wr& w, const Fighter& f);
FState ReadFighter(Rd& r);
void ApplyLook(Fighter& f, const FState& s);
void NetLeave();
void NetUpdate(float dt);

#endif
