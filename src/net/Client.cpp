// Playing in someone else's game: joining, and handling what the host sends.

#include "Client.hpp"

#include "../core/Utils.hpp"
#include "../game/Fighter.hpp"
#include "../game/Game.hpp"
#include "../game/KillCam.hpp"
#include "../game/Rounds.hpp"
#include "Interp.hpp"
#include "Multiplayer.hpp"
#include "../render/ViewModel.hpp"
#include "../save/Profile.hpp"
#include "../skins/Skins.hpp"
#include "../world/World.hpp"

// --- Joining ---
void NetJoin(uint64_t lobbyId, const std::string& label) {
    NetLeave();
    if (!transport::Available()) { net.status = "Steam isn't running. Open Steam, then restart the game to play online."; return; }
    if (!transport::Connect(lobbyId)) { net.status = "Couldn't join that game."; return; }
    net.mode = 2;
    net.status = "Joining " + label + " ...";
}

void NetClientHit(int victim, float dmg, bool head, const char* how) {
    Wr w(C_HIT);
    w.u8(MapIdx(victim)); w.f32(dmg); w.u8(head); w.u8(how[0] == 'S' ? 0 : how[0] == 'B' ? 2 : 1);
    transport::Send(0, w.b, true);
}

// --- Rounds and matches ---
// Back into the lobby, standing a little to the side of the host so we don't all spawn in one spot.
static void EnterLobby() {
    GoToLobby();
    const int k = net.myIndex;
    game.f[0].pos.x = (k % 2 ? 1.f : -1.f) * 1.3f * ((k + 1) / 2);
}

static void NetClientRoundReset() {
    BuildArena(game.round - 1);
    KillCamReset();
    for (auto& character : game.f) {
        character.vel        = {0, 0, 0};
        character.hp         = 100;
        character.alive      = true;
        character.weapon     = W_SNIPER;
        character.ammo       = MAG_SIZE;
        character.fireCd     = 0;
        character.knifeCd    = 0;
        character.reloadT    = 0;
        character.scopeT     = 0;
        character.wantScope  = false;
        character.swapT      = 0;
        character.eyeH       = EYE_STAND;
        character.sliding    = false;
        character.slideCd    = 0;
        character.landDip    = 0;
        character.deathT     = 0;
        character.swingT     = 0;
        character.recoilT    = 0;
        character.crouchHeld = false;
    }
    game.tracers.clear();
    game.fadeInT    =  game.round > 1 ? 0.6f : 0.f;
    game.labelT     =  2.5f;
    game.bannerT    =  0;
    game.roundKills =  0;
    game.killPopT   =  0;
    game.spectate   = -1;
    game.deathCamT  =  0;
    view            = ViewAnim{};
}

static void NetClientStart(Rd& r) {
    const int perTeam = r.u8();const bool ffa = r.u8(); const int numTeams = r.u8(); const int n = r.u8();
    std::vector<Fighter> list(n);
    for (auto& f : list) { f.name = r.str(); f.team = r.u8(); f.remote = r.u8() ? 0 : -1; }
    const int mine = r.u8();
    if (!r.ok || n <= 0 || mine >= n || numTeams <= 0) return;
    net.myFighter = mine;
    std::vector<Fighter> local(n);
    for (int i = 0; i < n; i++) local[MapIdx(i)] = list[i];
    for (auto& f : local) f.isPlayer = false;
    local[0].isPlayer = true;
    local[0].remote = -1;
    game.f = local;
    game.ffa = ffa; game.perTeam = perTeam; game.numTeams = numTeams;
    game.score.assign(numTeams, 0);
    game.round = 1; game.coinsEarned = 0; game.coachFlicks = 0; game.habit = Game::Habit{}; game.skillDelta = 0;
    game.feed.clear(); game.matchWinner = -1; game.roundWinner = -1;
    game.screen = SCR_MATCH; game.menu = MENU_NONE; game.phase = PH_FREEZE; game.phaseT = 4;
    BuildArena(0);
    net.inMatch = true;
    net.lastSpawnId = 0;
    DisableCursor();
}

// --- Match updates from the host ---
static void NetClientSnapshot(Rd& r) {
    const int phase = r.u8(); float phaseT = r.f32(), clock = r.f32(); const int round = r.u8(); const uint32_t sid = r.u32();
    const float hostT = r.f32();
    const int nt = r.u8();
    std::vector<int> sc(nt);
    for (auto& v : sc) v = r.u8();
    const int rw = r.u8() - 1, reason = r.u8(), mw = r.u8() - 1, n = r.u8();
    if (!r.ok || n != (int)game.f.size() || nt != game.numTeams) return;
    std::vector<FState> st(n);
    std::vector<float> hp(n), fy(n);
    for (int i = 0; i < n; i++) { st[i] = ReadFighter(r); hp[i] = (float)r.u8(); fy[i] = r.f32(); }
    if (!r.ok) return;
    game.round = round; game.score = sc; game.roundClock = clock; game.phaseT = phaseT; game.roundWinner = rw; game.matchWinner = mw;
    const bool newRound = sid != net.lastSpawnId;
    if (newRound) { net.lastSpawnId = sid; NetClientRoundReset(); }
    for (int i = 0; i < n; i++) {
        const int li = MapIdx(i);
        Fighter& f = game.f[li];
        const FState& s = st[i];
        const bool alive = s.flags & 1;
        if (li == 0) {   // me: the host only decides my health, death and spawn point
            if (newRound) { f.pos = s.pos; f.yaw = s.yaw; f.pitch = s.pitch; f.alive = alive; }
            if (hp[i] < f.hp && alive) game.damageFlash = 0.5f;
            f.hp = hp[i];
            if (f.alive && !alive) { f.alive = false; f.deathT = 0; f.fallYaw = fy[i]; }
        } else {
            if (newRound || (!f.alive && alive) || Vector3Distance(TrailNewest(f), s.pos) > 4.f) TrailSnap(f, hostT, s.pos, s.yaw, s.pitch);
            else TrailAdd(f, hostT, s.pos, s.yaw, s.pitch);
            ApplyLook(f, s);
            f.hp = hp[i];
            if (f.alive && !alive) { f.deathT = 0; f.fallYaw = fy[i]; }
            f.alive = alive;
        }
    }
    if (phase != (int)game.phase) {
        const int old = game.phase;
        game.phase = (Phase)phase;
        if (old == PH_FREEZE && phase == PH_LIVE) game.bannerT = 2.2f;
        if (phase == PH_ROUND_END) game.roundEndTotal = std::max(phaseT, 0.1f);   // the host chose how long the break is
        // The round result (and its coins) comes once: at the round's end, or straight at the match end if we
        // somehow missed the round end in between.
        if (phase == PH_ROUND_END || (phase == PH_MATCH_END && old != PH_ROUND_END)) {
            game.roundReason = ReasonText(rw, reason);
            if (rw >= 0 && rw == game.f[0].team) game.coinsEarned += 5;
        }
        if (phase == PH_MATCH_END) {
            const bool won = mw == game.f[0].team;
            game.coinsEarned += won ? 100 : 30;
            profile.coins += game.coinsEarned;
            if (won) profile.wins++; else profile.losses++;
            if (game.coachFlicks >= COACH_MIN_FLICKS) profile.coachMatches++;
            SaveProfile();
            EnableCursor();
        }
    }
}

static void NetClientFeed(Rd& r) {
    const int k = r.u8(), v = r.u8(), weapon = r.u8();
    const bool head = r.u8();
    if (!r.ok || k >= (int)game.f.size() || v >= (int)game.f.size()) return;
    const int lk = MapIdx(k), lv = MapIdx(v);
    Fighter &a = game.f[lk], &vic = game.f[lv];
    game.feed.push_back({a.name, vic.name, a.team, vic.team, weapon ? W_KNIFE : W_SNIPER, head, 5.f});
    if (game.feed.size() > 6) game.feed.erase(game.feed.begin());
    if (vic.alive) {
        const Vector3 away = Vector3Subtract(vic.pos, a.pos);
        vic.alive = false; vic.hp = 0; vic.deathT = 0; vic.sliding = false;
        vic.fallYaw = atan2f(away.x, away.z);
    }
    vic.deaths++;
    a.kills++;
    if (lv == 0) {
        game.deathCamT = DEATH_CAM_TIME; game.killerId = lk; game.damageFlash = 0.5f;
        KillCamOnDeath(lk, weapon ? W_KNIFE : W_SNIPER, head);
    }
    if (lk == 0) {
        KillCamOnKill(lv, weapon ? W_KNIFE : W_SNIPER, head);
        game.killPopT = 2.2f; game.killPopName = vic.name; game.killPopHead = head;
        game.coinsEarned += 10; game.roundKills++;
        game.hitMarkerT = 0.25f; game.hitWasKill = true;
    }
}

void NetClientInterpolate(float dt) {
    for (size_t i = 1; i < game.f.size(); i++)
        if (game.f[i].alive) TrailStep(game.f[i], dt);
}

// --- Messages from the host ---
// We're out of the game, one way or another. Go back to the Multiplayer tab and say why.
// juno: the saddest function in the game.
static void ClientDropped(int reason) {
    const bool was = net.connected;
    std::string why = net.rejectWhy;
    if (why.empty()) {
        switch (reason) {
            case transport::REASON_HOST_LEFT: why = "The host closed the game."; break;
            case transport::REASON_LOBBY_FULL: why = "That game is full."; break;
            case transport::REASON_NOT_JOINABLE: why = "That game isn't taking players right now (a match is probably running). Try again when it ends."; break;
            case transport::REASON_NOT_OURS: why = "That isn't a Bolt & Blade game."; break;
            case transport::REASON_TIMEOUT: why = "Lost the connection to the host."; break;
            case transport::REASON_JOIN_FAILED: why = "Couldn't join that game. It may have just closed."; break;
            default: why = was ? "Disconnected from the host." : "Couldn't join that game."; break;
        }
    }
    NetLeave();
    GoToLobby();
    net.status = why;
    game.menu = MENU_HUB_MP;  // the Multiplayer tab shows the reason at the bottom
    EnableCursor();
}

void NetClientHandle(const transport::Event& e) {
    if (e.type == transport::EV_CONNECT) {
        net.connected = true;
        net.helloT = 0;  // NetUpdate sends the hello
        net.status = "Connected. Joining the room...";
        return;
    }
    if (e.type == transport::EV_DISCONNECT) {
        ClientDropped(e.reason);
        return;
    }
    if (e.data.empty()) return;
    Rd r(e.data);
    switch (e.data[0]) {
        case S_REJECT:   // the host said no; leave on our side, Steam doesn't tell us
            net.rejectWhy = r.str();
            ClientDropped(transport::REASON_NONE);
            break;
        case S_ROOM: {
            net.roomPerTeam = r.u8(); net.roomFfa = r.u8(); net.bots = r.u8(); r.u8();
            const int n = r.u8();
            std::vector<NetMember> old = net.members;
            net.members.clear();
            for (int k = 0; k < n; k++) {
                NetMember m;
                m.name = r.str();
                for (const NetMember& o : old)   // keep them where they were, with what they had on
                    if (o.name == m.name) { m.avatar = o.avatar; m.inLobby = o.inLobby; m.loadout = o.loadout; m.hasLoadout = o.hasLoadout; }
                net.members.push_back(m);
            }
            net.myIndex = r.u8();
            if (!net.inRoom && r.ok) {
                net.inRoom = true;
                net.status.clear();
                // Into the host's lobby: walk around with everyone, and step onto a pad together to play.
                if (game.screen == SCR_LOBBY) {
                    EnterLobby();
                    Toast("Joined " + net.members[0].name + "'s lobby. Stand on a pad together to play");
                }
            }
        } break;
        case S_LOBBY: {   // where everyone is in the lobby, and the pad countdown
            if (net.inMatch) break;
            const float hostT = r.f32();
            const int pad = r.u8() - 1;
            const float padT = r.f32();
            const int n = r.u8();
            if (!r.ok || n != (int)net.members.size()) break;
            for (int k = 0; k < n; k++) {
                const bool here = r.u8();
                NetMember& m = net.members[k];
                if (!here) { m.inLobby = false; continue; }
                const FState st = ReadFighter(r);
                if (!r.ok) break;
                if (!m.inLobby || Vector3Distance(TrailNewest(m.avatar), st.pos) > 4.f) TrailSnap(m.avatar, hostT, st.pos, st.yaw, st.pitch);
                else TrailAdd(m.avatar, hostT, st.pos, st.yaw, st.pitch);
                ApplyLook(m.avatar, st);
                m.avatar.alive = true;
                m.avatar.name = m.name;
                m.avatar.team = k;
                m.inLobby = true;
            }
            net.padIndex = pad < (int)pads.size() ? pad : -1;
            net.padT = padT;
        } break;
        case S_LOADOUT: {   // what everyone has equipped (mine included, as the host last heard it)
            const int n = r.u8();
            if (!r.ok || n != (int)net.members.size()) break;   // an old list: a newer one is on its way
            for (int k = 0; k < n; k++) {
                const bool has = r.u8();
                const Loadout l = has ? ReadLoadout(r) : Loadout{};
                if (!r.ok) break;
                if (k == net.myIndex) continue;   // mine is always up to date here
                net.members[k].loadout = l;
                net.members[k].hasLoadout = has;
            }
        } break;
        case S_START: NetClientStart(r); break;
        case S_SNAP: if (net.inMatch) NetClientSnapshot(r); break;
        case S_FEED: if (net.inMatch) NetClientFeed(r); break;
        case S_KILLCLIP: if (net.inMatch) KillCamReceiveClip(r); break;   // the killer's recording of our death
        case S_TRACER: if (net.inMatch) { Vector3 a = r.v3(), b = r.v3(); if (r.ok) { game.tracers.push_back({a, b, 0.35f, {255, 120, 90, 255}}); KillCamShot(a, b, {255, 120, 90, 255}); } } break;
        case S_TOROOM:   // the match is over: back to the lobby with everyone
            net.inMatch = false;
            for (auto& m : net.members) { m.inLobby = false; TrailClear(m.avatar); }
            EnterLobby();
            break;
    }
}
