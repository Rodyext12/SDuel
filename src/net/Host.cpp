// Hosting a game: the room, starting matches, snapshots, and checking what players send.

#include "Host.hpp"

#include "../core/Utils.hpp"
#include "../core/Version.hpp"
#include "../game/Combat.hpp"
#include "../game/Fighter.hpp"
#include "../game/Game.hpp"
#include "../game/KillCam.hpp"
#include "Interp.hpp"
#include "Multiplayer.hpp"
#include "../world/World.hpp"

// --- The room and everyone's loadouts ---
// The room: mode, who's in it, and (sent to each player separately) which one of them they are.
static void NetHostRoomBroadcast() {
    for (size_t k = 1; k < net.members.size(); k++) {
        Wr w(S_ROOM);
        w.u8(net.roomPerTeam); w.u8(net.roomFfa); w.u8(net.bots); w.u8(NetCap()); w.u8((int)net.members.size());
        for (auto& m : net.members) w.str(m.name);
        w.u8((int)k);
        transport::Send(net.members[k].peer, w.b, true);
    }
    net.loadoutDirty = true;   // the list changed: everyone needs the loadouts in the new order
}

// What everyone has equipped, for the armory: when something changes, and every few seconds anyway.
static void NetHostLoadouts(float dt) {
    if (net.members.empty()) return;
    const Loadout mine = MyLoadout();
    if (!net.members[0].hasLoadout || !SameLoadout(mine, net.members[0].loadout)) net.loadoutDirty = true;
    net.members[0].loadout = mine;
    net.members[0].hasLoadout = true;
    net.loadoutT += dt;
    if (!net.loadoutDirty && net.loadoutT < 3.f) return;
    net.loadoutDirty = false;
    net.loadoutT = 0;
    Wr w(S_LOADOUT);
    w.u8((int)net.members.size());
    for (const NetMember& m : net.members) {
        w.u8(m.hasLoadout);
        if (m.hasLoadout) PackLoadout(w, m.loadout);
    }
    SendAll(w, true);
}

// --- Hosting and starting matches ---
void NetHost(int perTeam, bool ffa, bool bots, bool friendsOnly) {
    NetLeave();
    if (!transport::Available()) { net.status = "Steam isn't running. Open Steam, then restart the game to play online."; return; }
    net.mode = 1;
    net.perTeam = net.roomPerTeam = perTeam; net.ffa = net.roomFfa = ffa; net.bots = bots; net.friendsOnly = friendsOnly;
    if (!transport::Host(NetCap(), friendsOnly)) { NetLeave(); net.status = "Couldn't create the game on Steam."; return; }
    net.inRoom = true;
    NetMember me;
    me.name = PlayerName();
    net.members = {me};
    // Straight into the lobby: friends who join show up walking around with you.
    GoToLobby();
    Toast("Your lobby is open. Press R to invite friends");
}

void NetOnSpawnRound() {
    if (!NetIsHost()) return;
    net.spawnId++;
    for (auto& f : game.f) TrailClear(f);  // everyone starts the round from their spawn point
}

void NetHostStartMatchMode(int perTeam, bool ffa) {
    net.perTeam = perTeam;
    net.ffa = ffa;
    NetHostStartMatch();
}

void NetHostStartMatch() {
    net.padIndex = -1;
    const int H = (int)net.members.size();
    std::vector<Fighter> list;
    std::vector<int> names(24);
    for (int i = 0; i < 24; i++) names[i] = i;
    std::shuffle(names.begin(), names.end(), rng);
    int nb = 0;
    auto human = [&](int k, int team) {
        Fighter f;
        f.name = net.members[k].name; f.team = team; f.isPlayer = (k == 0);
        f.remote = k == 0 ? -1 : net.members[k].peer;
        net.members[k].fighter = (int)list.size();
        list.push_back(f);
    };
    auto bot = [&](int team) { Fighter f; f.name = BOT_NAMES[names[nb++ % 24]]; f.team = team; list.push_back(f); };
    int perTeam, numTeams;
    if (net.ffa) {
        for (int k = 0; k < H; k++) human(k, k);
        if (net.bots) while ((int)list.size() < 6) bot((int)list.size());
        numTeams = (int)list.size();
        perTeam = 1;
    } else {
        perTeam = net.bots ? net.perTeam : (H + 1) / 2;
        for (int t = 0; t < 2; t++) {   // players alternate teams, bots fill what's left
            int count = 0;
            for (int k = t; k < H; k += 2) { human(k, t); count++; }
            if (net.bots) for (; count < perTeam; count++) bot(t);
        }
        numTeams = 2;
    }
    BeginMatch(list, perTeam, net.ffa, numTeams);
    net.inMatch = true;
    for (int k = 1; k < H; k++) {
        Wr w(S_START);
        w.u8(perTeam); w.u8(net.ffa); w.u8(numTeams); w.u8((int)list.size());
        for (auto& f : list) { w.str(f.name); w.u8(f.team); w.u8(f.remote >= 0 || f.isPlayer); }
        w.u8(net.members[k].fighter);
        transport::Send(net.members[k].peer, w.b, true);
    }
}

void NetHostBackToRoom() {
    const Wr w(S_TOROOM);
    SendAll(w, true);
    net.inMatch = false;
    net.perTeam = net.roomPerTeam;
    net.ffa = net.roomFfa;
    for (auto& m : net.members) { m.fighter = -1; m.inLobby = false; TrailClear(m.avatar); }
    GoToLobby();  // everyone walks around the lobby again
    NetHostRoomBroadcast();
}

// --- The lobby ---
// Everyone sees everyone walking around, and standing on a pad together starts that mode.
void NetHostLobby(float dt) {
    NetHostLoadouts(dt);
    // Who's on which pad. A match starts when everyone in the room stands on the same (match) pad.
    int common = -2;
    bool everyone = true;
    for (size_t k = 0; k < net.members.size(); k++) {
        const NetMember& m = net.members[k];
        const bool here = k == 0 ? (game.screen == SCR_LOBBY && !game.f.empty()) : (m.inLobby && net.clock - m.lobbySeen < 1.f);
        const int pad = here ? PadAt(k == 0 ? game.f[0].pos : m.avatar.pos) : -1;
        if (pad < 0 || pads[pad].perTeam == 0) { everyone = false; break; }  // not on a pad, or on the range pad
        if (common == -2) common = pad;
        else if (common != pad) { everyone = false; break; }
    }
    const int H = (int)net.members.size();
    const bool fits = everyone && common >= 0 && H <= PadCap(common) && (net.bots || H >= 2);
    if (fits && game.menu == MENU_NONE) {
        if (net.padIndex != common) { net.padIndex = common; net.padT = 3.f; }
        net.padT -= dt;
        if (net.padT <= 0) { NetHostStartMatchMode(pads[common].perTeam, pads[common].ffa); return; }
    } else {
        net.padIndex = -1;
    }

    net.lobbySendT += dt;
    if (net.lobbySendT < 1.f / 15.f) return;
    net.lobbySendT = 0;
    Wr w(S_LOBBY);
    w.f32(net.clock);
    w.u8(net.padIndex + 1); w.f32(net.padT);
    w.u8(H);
    for (int k = 0; k < H; k++) {
        const NetMember& m = net.members[k];
        const bool here = k == 0 ? (game.screen == SCR_LOBBY && !game.f.empty()) : (m.inLobby && net.clock - m.lobbySeen < 1.f);
        w.u8(here);
        if (here) PackFighter(w, k == 0 ? game.f[0] : m.avatar);
    }
    SendAll(w, false);
}

// --- During a match: snapshots, kills and tracers ---
void NetHostSnapshot() {
    Wr w(S_SNAP);
    w.u8(game.phase); w.f32(game.phaseT); w.f32(game.roundClock); w.u8(game.round); w.u32(net.spawnId);
    w.f32(net.clock);  // the host's clock: clients use it to space out movement evenly
    w.u8(game.numTeams);
    for (int t = 0; t < game.numTeams; t++) w.u8(game.score[t]);
    w.u8(game.roundWinner + 1); w.u8(game.reasonCode); w.u8(game.matchWinner + 1);
    w.u8((int)game.f.size());
    for (auto& f : game.f) { PackFighter(w, f); w.u8((int)Clamp(f.hp, 0.f, 255.f)); w.f32(f.fallYaw); }
    SendAll(w, false);
}

void NetOnKill(int victim, int attacker, int weapon, bool head) {
    if (!NetIsHost()) return;
    Wr w(S_FEED);
    w.u8(attacker); w.u8(victim); w.u8(weapon); w.u8(head);
    SendAll(w, true);
}

void NetOnTracer(int shooter, Vector3 a, Vector3 b, Color) {
    if (NetIsHost()) { Wr w(S_TRACER); w.v3(a); w.v3(b); SendAll(w, false); }
    else if (NetIsClient() && shooter == 0) { Wr w(C_SHOT); w.v3(a); w.v3(b); transport::Send(0, w.b, true); }
}

// --- Messages from players ---
// mira: the host checks everything players send. because people.
void NetHostHandle(const transport::Event& e) {
    int mi = -1;
    for (size_t k = 1; k < net.members.size(); k++) if (net.members[k].peer == e.peer) mi = (int)k;
    if (e.type == transport::EV_CONNECT) return;  // wait for their hello
    if (e.type == transport::EV_DISCONNECT) {
        if (mi < 0) return;
        const NetMember m = net.members[mi];
        net.members.erase(net.members.begin() + mi);
        if (net.inMatch && m.fighter >= 0 && m.fighter < (int)game.f.size()) {
            Fighter& f = game.f[m.fighter];   // a bot takes over, or the slot stays empty
            f.remote = -1;
            if (net.bots) f.name += " (BOT)";
            else { f.alive = false; f.hp = 0; f.name += " (LEFT)"; }
        }
        Toast(m.name + " left");
        NetHostRoomBroadcast();
        return;
    }
    if (e.data.empty()) return;
    Rd r(e.data);
    switch (e.data[0]) {
        case C_HELLO: {
            const int ver = r.u8();
            std::string raw = r.str(), name;
            const std::string theirVersion = r.str(), theirBuild = r.str();  // empty from copies made before the check
            for (const char ch : raw) if (isalnum((unsigned char)ch) || ch == '_' || ch == '-' || ch == ' ') name += ch;
            if (name.size() > 24) name.resize(24);
            if (name.empty()) name = "Player";
            if (mi >= 0) { NetHostRoomBroadcast(); break; }  // a repeated hello from someone already in the room
            std::string why;
            if (ver != NET_VERSION || !SameVersion(theirVersion, theirBuild)) {
                const std::string theirs = theirVersion.empty() ? "an older version" : theirVersion + " (" + theirBuild + ")";
                why = "Different versions: the host has " + VersionString() + ", you have " + theirs + ". Update both and rebuild.";
            }
            else if (net.inMatch) why = "A match is already in progress. Try again when it ends.";
            else if ((int)net.members.size() >= NetCap()) why = "The room is full.";
            if (!why.empty()) {
                Wr w(S_REJECT); w.str(why);
                transport::Send(e.peer, w.b, true);
                transport::Kick(e.peer);
                return;
            }
            NetMember nm;
            nm.peer = e.peer;
            nm.name = name;
            net.members.push_back(nm);
            Toast(name + " joined your lobby");
            NetHostRoomBroadcast();
        } break;
        case C_LOBBY: {   // where they are in the lobby
            if (mi < 0 || net.inMatch) break;
            const float sentT = r.f32();
            const FState s = ReadFighter(r);
            if (!r.ok) break;
            NetMember& m = net.members[mi];
            const Vector3 p = {Clamp(s.pos.x, -LOBBY_R, LOBBY_R), Clamp(s.pos.y, 0.f, 6.f), Clamp(s.pos.z, -LOBBY_R, LOBBY_R)};
            if (!m.inLobby || Vector3Distance(TrailNewest(m.avatar), p) > 4.f) TrailSnap(m.avatar, sentT, p, s.yaw, s.pitch);
            else TrailAdd(m.avatar, sentT, p, s.yaw, Clamp(s.pitch, -1.5f, 1.5f));
            ApplyLook(m.avatar, s);
            m.avatar.alive = true;
            m.avatar.name = m.name;
            m.avatar.team = mi;
            m.inLobby = true;
            m.lobbySeen = net.clock;
        } break;
        case C_LOADOUT: {   // what they have equipped
            if (mi < 0) break;
            const Loadout l = ReadLoadout(r);
            if (!r.ok) break;
            NetMember& m = net.members[mi];
            if (!m.hasLoadout || !SameLoadout(l, m.loadout)) net.loadoutDirty = true;
            m.loadout = l;
            m.hasLoadout = true;
        } break;
        case C_STATE: {
            if (mi < 0 || !net.inMatch) break;
            const uint32_t sid = r.u32();
            const float sentT = r.f32();
            const FState s = ReadFighter(r);
            const int fi = net.members[mi].fighter;
            if (!r.ok || sid != net.spawnId || fi < 0 || fi >= (int)game.f.size()) break;
            Fighter& f = game.f[fi];
            if (!f.alive || f.remote < 0) break;
            Vector3 np = {Clamp(s.pos.x, -arenaX, arenaX), Clamp(s.pos.y, 0.f, 10.f), Clamp(s.pos.z, -arenaZ, arenaZ)};
            const Vector3 prev = TrailNewest(f);
            if (game.phase == PH_FREEZE) np = {f.pos.x, np.y, f.pos.z};    // no moving before the round starts
            if (Vector3Distance(np, prev) > 3.f && game.phase != PH_FREEZE) break;  // impossible jump: ignore it
            TrailAdd(f, sentT, np, s.yaw, Clamp(s.pitch, -1.5f, 1.5f));  // drawn smoothly by TrailStep
            ApplyLook(f, s);
        } break;
        case C_HIT: {
            if (mi < 0 || !net.inMatch || game.phase != PH_LIVE) break;
            const int v = r.u8(); float dmg = r.f32(); const bool head = r.u8(); const int how = r.u8();
            // Rate limits: nobody can shoot faster than the bolt cycles or swing faster than the knife allows.
            NetMember& mem = net.members[mi];
            if (how == 0) { if (net.clock - mem.lastShot < BOLT_TIME * 0.8f) break; mem.lastShot = net.clock; }
            else { if (net.clock - mem.lastKnife < 0.35f) break; mem.lastKnife = net.clock; }
            const int a = net.members[mi].fighter;
            if (!r.ok || a < 0 || a >= (int)game.f.size() || v >= (int)game.f.size()) break;
            Fighter &att = game.f[a], &vic = game.f[v];
            if (!att.alive || !vic.alive || att.team == vic.team) break;
            if (how == 0) dmg = 100.f;
            else if (Vector3Distance(att.pos, vic.pos) > 4.5f) break;  // knife reach (with some slack for lag)
            Damage(v, a, Clamp(dmg, 0.f, 100.f), head, how == 0 ? "SNIPER" : how == 2 ? "BACKSTAB" : "KNIFE");
        } break;
        case C_KILLCLIP: {   // a guest's recording of a kill they got: use it if it's our death, or pass it on
            if (mi < 0 || !net.inMatch || e.data.size() < 4) break;
            const int killer = e.data[1], victim = e.data[2];
            if (killer != net.members[mi].fighter || victim >= (int)game.f.size()) break;   // only your own kills
            if (victim == 0) { KillCamReceiveClip(r); break; }
            std::vector<uint8_t> fwd = e.data;
            fwd[0] = S_KILLCLIP;
            if (game.f[victim].remote > 0) transport::Send(game.f[victim].remote, fwd, true);
        } break;
        case C_SHOT: {
            if (mi < 0 || !net.inMatch) break;
            const Vector3 a = r.v3(), b = r.v3();
            if (!r.ok) break;
            game.tracers.push_back({a, b, 0.35f, {255, 120, 90, 255}});
            KillCamShot(a, b, {255, 120, 90, 255});
            Wr w(S_TRACER); w.v3(a); w.v3(b);
            SendAll(w, false, e.peer);
        } break;
    }
}
