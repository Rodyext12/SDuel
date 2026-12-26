#include "Multiplayer.hpp"
#include "../core/Version.hpp"
#include "net_transport.hpp"
#include "../game/Game.hpp"
#include "Client.hpp"
#include "Host.hpp"
#include "../save/Profile.hpp"
#include "../world/World.hpp"
#include "Interp.hpp"

// One player hosts inside their own game (their game runs the rounds and the bots).
// Everyone else joins their Steam lobby and talks to them through Steam. Each player moves their own character and reports their
// own hits; the host checks them, applies damage, and sends everyone the match state 30x a second.

NetState net;

bool NetIsHost() { return net.mode == 1; }

bool NetIsClient() { return net.mode == 2; }

int NetCap() { return net.roomFfa ? 6 : net.roomPerTeam * 2; }

std::string ModeName(int perTeam, bool ffa) { return ffa ? "FREE FOR ALL" : TextFormat("%dV%d", perTeam, perTeam); }

std::string PlayerName() {
    if (!profile.name.empty()) return profile.name;
    const std::string s = transport::SteamName();
    return s.empty() ? "Player" : s;
}

// On a client, my fighter is swapped with slot 0 so the rest of the code can treat game.f[0] as "me".
int MapIdx(int i) { const int m = net.myFighter; return i == m ? 0 : (i == 0 ? m : i); }

void NetSendKillClip(const Wr& w, int victimHost) {
    if (NetIsHost()) {
        if (victimHost > 0 && victimHost < (int)game.f.size() && game.f[victimHost].remote > 0)
            transport::Send(game.f[victimHost].remote, w.b, true);
    } else if (NetIsClient()) {
        transport::Send(0, w.b, true);
    }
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

int PadAt(Vector3 pos) {
    for (size_t i = 0; i < pads.size(); i++)
        if (Vector2Distance({pos.x, pos.z}, {pads[i].pos.x, pads[i].pos.z}) < 1.15f && pos.y < 0.5f) return (int)i;
    return -1;
}

int PadCap(int pad) { return pads[pad].ffa ? 6 : pads[pad].perTeam * 2; }

void NetLeave() {
    transport::Close();
    const std::vector<transport::Found> keep = net.games;
    net = NetState{};
    net.games = keep;  // keep the games list on screen
}

// Steam handed us a lobby to join (a friend's "Join Game", or an accepted invite).
static void HandleJoinRequest() {
    const uint64_t id = transport::TakeJoinRequest();
    if (!id) return;
    if (net.inMatch || game.screen != SCR_LOBBY) { Toast("Finish this match first, then join from the Multiplayer tab."); return; }
    NetJoin(id, "your friend's game");
}

void NetUpdate(float dt) {
    // Poll every frame, even offline: it runs Steam's callbacks (games list answers, invites).
    std::vector<transport::Event> evs;
    transport::Poll(evs);
    HandleJoinRequest();

    if (net.mode == 0) {
        // Keep the games list fresh while the Multiplayer tab is open.
        if (game.menu == MENU_HUB_MP && transport::Available()) {
            net.listT -= dt;
            if (net.listT <= 0) { net.listT = 4.f; transport::RefreshLobbies(); }
            transport::Lobbies(net.games);
        } else {
            net.listT = 0;
        }
        return;
    }
    net.clock += dt;
    if (!net.inMatch)
        for (auto& m : net.members) if (m.inLobby) TrailStep(m.avatar, dt);
    for (auto& e : evs) {
        if (net.mode == 1) NetHostHandle(e);
        else if (net.mode == 2) NetClientHandle(e);
        if (net.mode == 0) break;
    }
    if (net.mode == 1) {
        const int st = transport::HostState();
        if (st == transport::HOST_FAILED) {
            NetLeave();
            net.status = "Couldn't create the game on Steam. Check that Steam is online, then try again.";
            game.menu = MENU_HUB_MP;
            return;
        }
        net.infoT -= dt;
        if (st == transport::HOST_READY && net.infoT <= 0) {
            net.infoT = 1.f;
            const transport::LobbyInfo info{PlayerName(), ModeName(net.roomPerTeam, net.roomFfa), (int)net.members.size(), NetCap(), net.inMatch,
                                            GAME_VERSION, BB_BUILD_ID};
            transport::SetLobbyInfo(info, !net.inMatch && (int)net.members.size() < NetCap());
        }
        net.sendT += dt;
        if (net.inMatch && net.sendT >= 1.f / 30.f) { net.sendT = 0; NetHostSnapshot(); }
        if (!net.inMatch) NetHostLobby(dt);  // everyone's positions, and the pad countdown
    } else if (net.mode == 2) {
        net.connectT += dt;
        if (!net.inRoom && net.connectT > 15.f) {
            NetLeave();
            net.status = "Couldn't join that game. It may have closed, or Steam is having trouble. Try again.";
            return;
        }
        // Say hello again until the host lets us into the room (the first one can arrive too early).
        if (net.connected && !net.inRoom) {
            net.helloT -= dt;
            if (net.helloT <= 0) {
                net.helloT = 1.5f;
                Wr w(C_HELLO);
                w.u8(NET_VERSION);
                w.str(PlayerName());
                w.str(GAME_VERSION);  // checked by the host: both players need the same version
                w.str(BB_BUILD_ID);
                transport::Send(0, w.b, true);
            }
        }
        // In the lobby: tell the host where I am, so everyone sees me walking around.
        net.lobbySendT += dt;
        if (net.inRoom && !net.inMatch && game.screen == SCR_LOBBY && !game.f.empty() && net.lobbySendT >= 1.f / 15.f) {
            net.lobbySendT = 0;
            Wr w(C_LOBBY);
            w.f32(net.clock);
            PackFighter(w, game.f[0]);
            transport::Send(0, w.b, false);
        }
        net.sendT += dt;
        if (net.inMatch && net.sendT >= 1.f / 30.f) {
            net.sendT = 0;
            Wr w(C_STATE);
            w.u32(net.lastSpawnId);
            w.f32(net.clock);  // our clock, so the host can space our moves out evenly
            PackFighter(w, game.f[0]);
            transport::Send(0, w.b, false);
        }
    }
}
