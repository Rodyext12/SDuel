#include "net/Multiplayer.hpp"
#include "net/net_transport.hpp"
#include "game/Game.hpp"
#include "net/Client.hpp"
#include "net/Host.hpp"
#include "save/Profile.hpp"

// One player hosts inside their own game (their game runs the rounds and the bots).
// Everyone else connects to them. Each player moves their own character and reports their
// own hits; the host checks them, applies damage, and sends everyone the match state 30x a second.

NetState net;

bool NetIsHost() { return net.mode == 1; }

bool NetIsClient() { return net.mode == 2; }

int NetCap() { return net.ffa ? 6 : net.perTeam * 2; }

std::string ModeName(int perTeam, bool ffa) { return ffa ? "FREE FOR ALL" : TextFormat("%dV%d", perTeam, perTeam); }

std::string PlayerName() { return profile.name.empty() ? "Player" : profile.name; }

// On a client, my fighter is swapped with slot 0 so the rest of the code can treat game.f[0] as "me".
int MapIdx(int i) { int m = net.myFighter; return i == m ? 0 : (i == 0 ? m : i); }

// Join codes: the host's IP address plus the room's secret, as 13 letters/digits (e.g. 4KQ9Z-T2HX-M7PQ).
// Without the secret part nobody can join or read the traffic, so only share it with people you want in.
static const char* B32 = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

static std::string ToB32(uint64_t v, int chars) {
    std::string s;
    for (int i = chars - 1; i >= 0; i--) s += B32[(v >> (i * 5)) & 31];
    return s;
}

static bool FromB32(const std::string& t, uint64_t& v) {
    v = 0;
    for (char ch : t) {
        if (ch == 'O') ch = '0';
        if (ch == 'I' || ch == 'L') ch = '1';
        const char* p = ch ? strchr(B32, ch) : nullptr;
        if (!p) return false;
        v = v * 32 + (uint64_t)(p - B32);
    }
    return true;
}

std::string MakeCode(const std::string& ip, uint32_t secret) {
    unsigned a, b, c, d;
    if (sscanf(ip.c_str(), "%u.%u.%u.%u", &a, &b, &c, &d) != 4 || a > 255 || b > 255 || c > 255 || d > 255) return "";
    std::string s = ToB32(((uint64_t)a << 24) | (b << 16) | (c << 8) | d, 7) + ToB32(secret & 0x3FFFFFFF, 6);
    return s.substr(0, 5) + "-" + s.substr(5, 4) + "-" + s.substr(9);
}

bool ParseCode(const std::string& in, std::string& ip, uint32_t& secret) {
    std::string t;
    for (char ch : in) if (ch != ' ' && ch != '-') t += (char)toupper((unsigned char)ch);
    uint64_t v, sec;
    if (t.size() != 13 || !FromB32(t.substr(0, 7), v) || !FromB32(t.substr(7), sec) || v > 0xFFFFFFFFull) return false;
    ip = TextFormat("%u.%u.%u.%u", (unsigned)(v >> 24) & 255, (unsigned)(v >> 16) & 255, (unsigned)(v >> 8) & 255, (unsigned)v & 255);
    secret = (uint32_t)sec;
    return true;
}

void SendAll(const Wr& w, bool reliable, int except) {
    for (auto& m : net.members) if (m.peer > 0 && m.peer != except) transport::Send(m.peer, w.b, reliable);
}

void PackFighter(Wr& w, const Fighter& f) {
    w.v3(f.pos); w.v3(f.vel); w.f32(f.yaw); w.f32(f.pitch); w.f32(f.eyeH);
    w.u8((f.alive ? 1 : 0) | (f.grounded ? 2 : 0) | (f.sliding ? 4 : 0) | (f.heavySwing ? 8 : 0) | (f.swingSide > 0 ? 16 : 0));
    w.u8(f.weapon); w.q8(f.scopeT); w.q8(f.swingT); w.q8(f.recoilT); w.f32(f.walkPhase);
}

FState ReadFighter(Rd& r) {
    FState s;
    s.pos = r.v3(); s.vel = r.v3(); s.yaw = r.f32(); s.pitch = r.f32(); s.eyeH = Clamp(r.f32(), 0.5f, 2.f);
    s.flags = r.u8(); s.weapon = r.u8() ? 1 : 0; s.scopeT = r.q8(); s.swingT = r.q8(); s.recoilT = r.q8(); s.walkPhase = r.f32();
    return s;
}

void ApplyLook(Fighter& f, const FState& s) {
    f.vel = s.vel; f.eyeH = s.eyeH;
    f.grounded = s.flags & 2; f.sliding = s.flags & 4; f.heavySwing = s.flags & 8; f.swingSide = (s.flags & 16) ? 1 : -1;
    f.weapon = s.weapon; f.scopeT = s.scopeT; f.swingT = s.swingT; f.recoilT = s.recoilT; f.walkPhase = s.walkPhase;
}

void NetLeave() {
    if (net.mode == 0 && !transport::Active()) { transport::DiscClose(); return; }
    bool wasHost = net.mode == 1;
    transport::Close();
    transport::DiscClose();
    if (wasHost) transport::UpnpStop();
    net = NetState{};
}

void NetUpdate(float dt) {
    if (net.mode == 0) {
        // Look for games on the local network while the Multiplayer tab is open.
        if (game.menu == MENU_HUB_MP) {
            transport::DiscClientOpen();
            net.discT -= dt;
            if (net.discT <= 0) { net.discT = 1.f; transport::DiscClientQuery(DISC_PORT); }
            std::vector<transport::Found> fs;
            transport::DiscClientPoll(fs);
            for (auto& f : fs) {
                char name[48] = {0}, mode[24] = {0}, sec[16] = {0};
                int pl = 0, cap = 0, busy = 0;
                if (sscanf(f.text.c_str(), "SDGAME|%47[^|]|%23[^|]|%d|%d|%d|%15s", name, mode, &pl, &cap, &busy, sec) != 6) continue;
                uint64_t secv = 0;
                bool hasSecret = strlen(sec) == 6 && FromB32(sec, secv);
                std::string ip = f.ip == "127.0.0.1" ? "127.0.0.1" : f.ip;
                auto it = std::find_if(net.lan.begin(), net.lan.end(), [&](const LanGame& g) { return g.name == name && (g.ip == ip || ip == "127.0.0.1" || g.ip == "127.0.0.1"); });
                if (it == net.lan.end()) { net.lan.push_back({}); it = net.lan.end() - 1; it->ip = ip; }
                if (ip != "127.0.0.1") it->ip = ip;  // prefer the real address over this PC's loopback
                it->name = name; it->mode = mode; it->players = pl; it->cap = cap; it->busy = busy; it->age = 0;
                it->secret = hasSecret ? (int64_t)secv : -1;
            }
            for (auto& g : net.lan) g.age += dt;
            net.lan.erase(std::remove_if(net.lan.begin(), net.lan.end(), [](const LanGame& g) { return g.age > 3.5f; }), net.lan.end());
        } else {
            transport::DiscClose();
            net.lan.clear();
        }
        return;
    }
    net.clock += dt;
    std::vector<transport::Event> evs;
    transport::Poll(evs);
    for (auto& e : evs) {
        if (net.mode == 1) NetHostHandle(e);
        else if (net.mode == 2) NetClientHandle(e);
        if (net.mode == 0) break;
    }
    if (net.mode == 1) {
        std::string info = TextFormat("SDGAME|%s|%s|%d|%d|%d", PlayerName().c_str(), ModeName(net.perTeam, net.ffa).c_str(),
                                      (int)net.members.size(), NetCap(), net.inMatch ? 1 : 0);
        transport::DiscHostPoll(info + "|" + ToB32(net.secret, 6), info + "|-");
        net.ipT -= dt;
        if (net.ipT <= 0) { net.ipT = 2.f; std::string ip = transport::LocalIP(); if (!ip.empty()) net.lanIP = ip; }
        net.sendT += dt;
        if (net.inMatch && net.sendT >= 1.f / 30.f) { net.sendT = 0; NetHostSnapshot(); }
    } else if (net.mode == 2) {
        net.connectT += dt;
        if (!net.connected && net.connectT > 6.f) {
            NetLeave();
            net.status = "Couldn't connect. Check the code, and ask the host to check their router (see their room screen).";
            return;
        }
        net.sendT += dt;
        if (net.inMatch && net.sendT >= 1.f / 30.f) {
            net.sendT = 0;
            Wr w(C_STATE);
            w.u32(net.lastSpawnId);
            PackFighter(w, game.f[0]);
            transport::Send(0, w.b, false);
        }
    }
}
