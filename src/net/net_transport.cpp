// The low-level networking on Steam: lobbies for finding games, Steam messages for the traffic.

#include "net_transport.hpp"

#include <steam/steam_api_flat.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <vector>

// How it fits together:
//  - The host creates a Steam lobby. The lobby is only the "room list" entry and the member list; the
//    lobby's data holds what the games list shows (host name, mode, players, in a match or not).
//  - Joining a game means joining its lobby. Once we're in, we talk to the lobby owner (the host)
//    with ISteamNetworkingMessages, which goes peer to peer when it can and through Valve's relay
//    servers when routers get in the way.
//  - Leaving the lobby, or the host's lobby disappearing, is how disconnects are noticed.
//
// This file only uses Steam's plain C functions (steam_api_flat.h) and reads Steam's events itself
// ("manual dispatch"). Steam's C++ classes only line up with the compiler Valve used for the DLL (MSVC
// on Windows), so a MinGW build would call the wrong functions. Plain C calls work with every compiler:
// Visual Studio, MinGW cross-compiling from Linux, and GCC/Clang on Linux.

namespace transport {

// Every lobby we create carries this tag. App 480 is shared by lots of test projects,
// so the games list only shows lobbies with our tag.
static const char* GAME_TAG_KEY = "bb_game";
static const char* GAME_TAG = "boltandblade-1";
static const AppId_t TEST_APP_ID = 480;

static bool steamOk = false;
static HSteamPipe pipe = 0;
static ISteamMatchmaking* MM = nullptr;
static ISteamFriends* FR = nullptr;
static ISteamNetworkingMessages* MSG = nullptr;
static ISteamNetworkingUtils* UT = nullptr;

static SteamNetworkingIdentity Ident(uint64 id) {
    SteamNetworkingIdentity i;
    i.Clear();
    SteamAPI_SteamNetworkingIdentity_SetSteamID64(&i, id);
    return i;
}

static uint64 IdOf(const SteamNetworkingIdentity& ident) {
    SteamNetworkingIdentity copy = ident;
    return SteamAPI_SteamNetworkingIdentity_GetSteamID64(&copy);
}

static double Now() { return (double)SteamAPI_ISteamNetworkingUtils_GetLocalTimestamp(UT) / 1e6; }

static std::string LobbyData(uint64 lobby, const char* key) {
    const char* v = SteamAPI_ISteamMatchmaking_GetLobbyData(MM, lobby, key);
    return v ? v : "";
}

// --- State ---
static uint64 lobby = 0;
static bool hosting = false, joined = false;
static std::vector<Event> pending;
static uint64_t joinRequest = 0;
static bool overlayOpen = false;

// Host side
static int hostState = HOST_IDLE;
static std::map<uint64, int> peerOf;      // Steam account -> peer id
static std::map<int, uint64> idOf;        // peer id -> Steam account
static std::map<int, double> kickAt;      // peers we're dropping, and when to close the session
static std::map<uint64, double> waiting;  // session requests from people Steam hasn't listed in the lobby yet
static int nextPeer = 1;

// Client side
static uint64 host = 0;

// Games list
static bool searching = false;
static std::vector<uint64> publicLobbies;
static std::map<uint64, uint64> friendLobbies;  // lobby -> the friend in it
// Checking every friend at once can take a while with a big friends list (each check asks the Steam
// client), so the check is spread over several frames.
static std::map<uint64, uint64> friendScanFound;
static int friendScanNext = -1, friendScanCount = 0;

// The async calls we're waiting on. Steam answers them through SteamAPICallCompleted_t.
static SteamAPICall_t createCall = 0, enterCall = 0, listCall = 0;

static bool InLobby(uint64 who) {
    if (!lobby) return false;
    const int n = SteamAPI_ISteamMatchmaking_GetNumLobbyMembers(MM, lobby);
    for (int i = 0; i < n; i++) if (SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex(MM, lobby, i) == who) return true;
    return false;
}

static void CloseSession(uint64 who) {
    const SteamNetworkingIdentity i = Ident(who);
    SteamAPI_ISteamNetworkingMessages_CloseSessionWithUser(MSG, i);
}

static void ForgetPeer(int peer) {
    auto it = idOf.find(peer);
    if (it == idOf.end()) return;
    CloseSession(it->second);
    peerOf.erase(it->second);
    idOf.erase(it);
    kickAt.erase(peer);
}

static void Reset() {
    if (lobby) SteamAPI_ISteamMatchmaking_LeaveLobby(MM, lobby);
    for (auto& kv : idOf) CloseSession(kv.second);
    if (host) CloseSession(host);
    lobby = host = 0;
    hosting = joined = false;
    hostState = HOST_IDLE;
    createCall = enterCall = 0;
    peerOf.clear();
    idOf.clear();
    kickAt.clear();
    waiting.clear();
    nextPeer = 1;
}

// Client: leave and tell the game why.
static void Drop(int why) {
    const bool was = joined || lobby;
    Reset();
    if (was) pending.push_back({EV_DISCONNECT, 0, {}, why});
}

static void PeerLeft(uint64 who) {
    if (hosting) {
        auto it = peerOf.find(who);
        if (it == peerOf.end()) return;
        const int peer = it->second;
        ForgetPeer(peer);
        pending.push_back({EV_DISCONNECT, peer, {}, REASON_NONE});
    } else if (joined && who == host) {
        Drop(REASON_HOST_LEFT);
    }
}

// --- Answers to our async calls ---
static void OnCreated(const LobbyCreated_t& r, bool ioFail) {
    if (!hosting) {  // closed before Steam answered
        if (!ioFail && r.m_eResult == k_EResultOK) SteamAPI_ISteamMatchmaking_LeaveLobby(MM, r.m_ulSteamIDLobby);
        return;
    }
    if (ioFail || r.m_eResult != k_EResultOK) { hostState = HOST_FAILED; return; }
    lobby = r.m_ulSteamIDLobby;
    SteamAPI_ISteamMatchmaking_SetLobbyData(MM, lobby, GAME_TAG_KEY, GAME_TAG);
    hostState = HOST_READY;
}

static void OnEntered(const LobbyEnter_t& r, bool ioFail) {
    if (hosting || !lobby || r.m_ulSteamIDLobby != lobby) return;
    const uint32 resp = ioFail ? (uint32)k_EChatRoomEnterResponseError : r.m_EChatRoomEnterResponse;
    if (resp != k_EChatRoomEnterResponseSuccess) {
        const int why = resp == k_EChatRoomEnterResponseFull ? REASON_LOBBY_FULL
                : resp == k_EChatRoomEnterResponseNotAllowed ? REASON_NOT_JOINABLE  // the host closed it during a match
                : REASON_JOIN_FAILED;
        Drop(why);
        return;
    }
    if (LobbyData(lobby, GAME_TAG_KEY) != GAME_TAG) { Drop(REASON_NOT_OURS); return; }
    host = SteamAPI_ISteamMatchmaking_GetLobbyOwner(MM, lobby);
    joined = true;
    pending.push_back({EV_CONNECT, 0, {}, REASON_NONE});
}

static void OnList(const LobbyMatchList_t& r, bool ioFail) {
    searching = false;
    publicLobbies.clear();
    if (ioFail) return;
    for (uint32 i = 0; i < r.m_nLobbiesMatching; i++) publicLobbies.push_back(SteamAPI_ISteamMatchmaking_GetLobbyByIndex(MM, (int)i));
}

static void OnCallCompleted(const SteamAPICallCompleted_t& c) {
    std::vector<uint8> buf(c.m_cubParam);
    bool failed = false;
    if (!SteamAPI_ManualDispatch_GetAPICallResult(pipe, c.m_hAsyncCall, buf.data(), (int)buf.size(), c.m_iCallback, &failed)) return;
    if (c.m_hAsyncCall == createCall && c.m_iCallback == LobbyCreated_t::k_iCallback) {
        createCall = 0;
        LobbyCreated_t r; memcpy(&r, buf.data(), std::min(sizeof r, buf.size()));
        OnCreated(r, failed);
    } else if (c.m_hAsyncCall == enterCall && c.m_iCallback == LobbyEnter_t::k_iCallback) {
        enterCall = 0;
        LobbyEnter_t r; memcpy(&r, buf.data(), std::min(sizeof r, buf.size()));
        OnEntered(r, failed);
    } else if (c.m_hAsyncCall == listCall && c.m_iCallback == LobbyMatchList_t::k_iCallback) {
        listCall = 0;
        LobbyMatchList_t r; memcpy(&r, buf.data(), std::min(sizeof r, buf.size()));
        OnList(r, failed);
    }
}

// --- Events Steam sends on its own ---
static void OnEvent(int id, const uint8* data, int size) {
    switch (id) {
        case SteamAPICallCompleted_t::k_iCallback: {
            SteamAPICallCompleted_t c; memcpy(&c, data, std::min((int)sizeof c, size));
            OnCallCompleted(c);
        } break;

        case GameOverlayActivated_t::k_iCallback: {
            GameOverlayActivated_t r; memcpy(&r, data, std::min((int)sizeof r, size));
            overlayOpen = r.m_bActive != 0;
        } break;

        // A friend clicked "Join Game" on us in Steam, or we accepted an invite.
        case GameLobbyJoinRequested_t::k_iCallback: {
            GameLobbyJoinRequested_t r; memcpy(&r, data, std::min((int)sizeof r, size));
            joinRequest = r.m_steamIDLobby.ConvertToUint64();
        } break;

        // Someone joined or left the lobby.
        case LobbyChatUpdate_t::k_iCallback: {
            LobbyChatUpdate_t r; memcpy(&r, data, std::min((int)sizeof r, size));
            if (!lobby || r.m_ulSteamIDLobby != lobby) break;
            if (BChatMemberStateChangeRemoved(r.m_rgfChatMemberStateChange)) PeerLeft(r.m_ulSteamIDUserChanged);
        } break;

        // Steam asks whether we want to talk to someone. Only people in our lobby get through.
        case SteamNetworkingMessagesSessionRequest_t::k_iCallback: {
            SteamNetworkingMessagesSessionRequest_t r; memcpy(&r, data, std::min((int)sizeof r, size));
            const uint64 who = IdOf(r.m_identityRemote);
            if (hosting) {
                // The lobby's member list can lag a moment behind their first packet, so give them a few seconds.
                if (InLobby(who)) SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser(MSG, r.m_identityRemote);
                else waiting[who] = Now() + 5.0;
            } else if (joined && who == host) {
                SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser(MSG, r.m_identityRemote);
            }
        } break;

        case SteamNetworkingMessagesSessionFailed_t::k_iCallback: {
            SteamNetworkingMessagesSessionFailed_t r; memcpy(&r, data, std::min((int)sizeof r, size));
            const uint64 who = IdOf(r.m_info.m_identityRemote);
            if (hosting) PeerLeft(who);
            else if (joined && who == host) Drop(REASON_TIMEOUT);
        } break;
    }
}

static void RunSteamEvents() {
    SteamAPI_ManualDispatch_RunFrame(pipe);
    CallbackMsg_t msg;
    while (SteamAPI_ManualDispatch_GetNextCallback(pipe, &msg)) {
        OnEvent(msg.m_iCallback, msg.m_pubParam, msg.m_cubParam);
        SteamAPI_ManualDispatch_FreeLastCallback(pipe);
    }
}

// --- The public functions ---
// mira: if Steam won't start, check that Steam is open. yes I know. just check.
bool Init() {
    // Without steam_appid.txt Steam doesn't know which game this is; App 480 is Valve's public test app.
    if (FILE* f = fopen("steam_appid.txt", "r")) fclose(f);
    else if (FILE* w = fopen("steam_appid.txt", "w")) { fprintf(w, "%u", TEST_APP_ID); fclose(w); }

    SteamErrMsg err;
    if (SteamAPI_InitFlat(&err) != k_ESteamAPIInitResult_OK) {
        printf("Steam: %s\n", err);
        return false;
    }
    SteamAPI_ManualDispatch_Init();
    pipe = SteamAPI_GetHSteamPipe();
    MM = SteamAPI_SteamMatchmaking_v009();
    FR = SteamAPI_SteamFriends_v018();
    MSG = SteamAPI_SteamNetworkingMessages_SteamAPI_v002();
    UT = SteamAPI_SteamNetworkingUtils_SteamAPI_v004();
    if (!MM || !FR || !MSG || !UT) { SteamAPI_Shutdown(); return false; }
    SteamAPI_ISteamNetworkingUtils_InitRelayNetworkAccess(UT);  // start finding relay servers now so the first connection is quick
    steamOk = true;
    return true;
}

bool Available() { return steamOk; }

void Shutdown() {
    if (!steamOk) return;
    Close();
    SteamAPI_Shutdown();
    steamOk = false;
}

std::string SteamName() {
    if (!steamOk) return "";
    const char* n = SteamAPI_ISteamFriends_GetPersonaName(FR);
    return n ? n : "";
}

bool Host(int maxPlayers, bool friendsOnly) {
    if (!steamOk) return false;
    Close();
    hosting = true;
    hostState = HOST_CREATING;
    createCall = SteamAPI_ISteamMatchmaking_CreateLobby(MM, friendsOnly ? k_ELobbyTypeFriendsOnly : k_ELobbyTypePublic, std::max(2, maxPlayers));
    if (createCall == k_uAPICallInvalid) hostState = HOST_FAILED;
    return true;
}

int HostState() { return steamOk ? hostState : HOST_FAILED; }

void SetLobbyInfo(const LobbyInfo& info, bool canJoin) {
    if (!steamOk || !hosting || !lobby) return;
    // Steam only sends changes, so setting the same values again costs nothing.
    SteamAPI_ISteamMatchmaking_SetLobbyData(MM, lobby, "name", info.name.c_str());
    SteamAPI_ISteamMatchmaking_SetLobbyData(MM, lobby, "mode", info.mode.c_str());
    SteamAPI_ISteamMatchmaking_SetLobbyData(MM, lobby, "players", std::to_string(info.players).c_str());
    SteamAPI_ISteamMatchmaking_SetLobbyData(MM, lobby, "cap", std::to_string(info.cap).c_str());
    SteamAPI_ISteamMatchmaking_SetLobbyData(MM, lobby, "busy", info.busy ? "1" : "0");
    SteamAPI_ISteamMatchmaking_SetLobbyData(MM, lobby, "ver", info.version.c_str());
    SteamAPI_ISteamMatchmaking_SetLobbyData(MM, lobby, "build", info.build.c_str());
    SteamAPI_ISteamMatchmaking_SetLobbyJoinable(MM, lobby, canJoin);
}

void InviteFriends() {
    if (steamOk && lobby) SteamAPI_ISteamFriends_ActivateGameOverlayInviteDialog(FR, lobby);
}

bool Connect(uint64_t lobbyId) {
    if (!steamOk || lobbyId == 0) return false;
    Close();
    lobby = lobbyId;
    enterCall = SteamAPI_ISteamMatchmaking_JoinLobby(MM, lobby);
    return enterCall != k_uAPICallInvalid;
}

void RefreshLobbies() {
    if (!steamOk) return;
    if (!searching) {
        SteamAPI_ISteamMatchmaking_AddRequestLobbyListStringFilter(MM, GAME_TAG_KEY, GAME_TAG, k_ELobbyComparisonEqual);
        SteamAPI_ISteamMatchmaking_AddRequestLobbyListDistanceFilter(MM, k_ELobbyDistanceFilterWorldwide);
        SteamAPI_ISteamMatchmaking_AddRequestLobbyListResultCountFilter(MM, 30);
        listCall = SteamAPI_ISteamMatchmaking_RequestLobbyList(MM);
        searching = listCall != k_uAPICallInvalid;
    }
    // Friends' games, including friends-only ones that the public search doesn't return. Poll() works
    // through the friends list a few at a time.
    if (friendScanNext < 0) {
        friendScanNext = 0;
        friendScanCount = SteamAPI_ISteamFriends_GetFriendCount(FR, k_EFriendFlagImmediate);
        friendScanFound.clear();
    }
}

static void ScanSomeFriends() {
    if (friendScanNext < 0) return;
    for (int k = 0; k < 16 && friendScanNext < friendScanCount; k++, friendScanNext++) {
        const uint64 f = SteamAPI_ISteamFriends_GetFriendByIndex(FR, friendScanNext, k_EFriendFlagImmediate);
        FriendGameInfo_t g;
        if (!SteamAPI_ISteamFriends_GetFriendGamePlayed(FR, f, &g)) continue;
        if (g.m_gameID.AppID() != TEST_APP_ID || !g.m_steamIDLobby.IsValid()) continue;
        const uint64 l = g.m_steamIDLobby.ConvertToUint64();
        friendScanFound[l] = f;
        SteamAPI_ISteamMatchmaking_RequestLobbyData(MM, l);  // the answer fills in GetLobbyData below
    }
    if (friendScanNext >= friendScanCount) {
        friendLobbies = friendScanFound;
        friendScanNext = -1;
    }
}

bool Searching() { return steamOk && searching; }

static bool ReadLobby(uint64 id, LobbyInfo& out) {
    if (LobbyData(id, GAME_TAG_KEY) != GAME_TAG) return false;
    out.name = LobbyData(id, "name");
    out.mode = LobbyData(id, "mode");
    out.players = atoi(LobbyData(id, "players").c_str());
    out.cap = atoi(LobbyData(id, "cap").c_str());
    out.busy = LobbyData(id, "busy") == "1";
    out.version = LobbyData(id, "ver");
    out.build = LobbyData(id, "build");
    return !out.name.empty();
}

void Lobbies(std::vector<Found>& out) {
    out.clear();
    if (!steamOk) return;
    std::set<uint64> seen;
    for (auto& kv : friendLobbies) {
        Found f;
        if (!ReadLobby(kv.first, f.info)) continue;
        f.id = kv.first;
        f.fromFriend = true;
        const char* nm = SteamAPI_ISteamFriends_GetFriendPersonaName(FR, kv.second);
        f.friendName = nm ? nm : "";
        out.push_back(f);
        seen.insert(kv.first);
    }
    for (const uint64 id : publicLobbies) {
        if (seen.count(id)) continue;
        Found f;
        if (!ReadLobby(id, f.info)) continue;
        f.id = id;
        out.push_back(f);
    }
}

bool OverlayActive() { return steamOk && overlayOpen; }

uint64_t TakeJoinRequest() {
    const uint64_t id = joinRequest;
    joinRequest = 0;
    return id;
}

void Poll(std::vector<Event>& out) {
    if (!steamOk) return;
    RunSteamEvents();
    ScanSomeFriends();

    // A client also notices the host leaving if lobby ownership moves to someone else.
    if (!hosting && joined && SteamAPI_ISteamMatchmaking_GetLobbyOwner(MM, lobby) != host) Drop(REASON_HOST_LEFT);

    const double now = Now();
    for (auto it = waiting.begin(); it != waiting.end();) {
        if (hosting && InLobby(it->first)) {
            const SteamNetworkingIdentity i = Ident(it->first);
            SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser(MSG, i);
            it = waiting.erase(it);
        } else if (now > it->second) {
            it = waiting.erase(it);
        } else {
            ++it;
        }
    }
    // Close sessions with kicked players once the goodbye message has had time to arrive.
    for (auto it = kickAt.begin(); it != kickAt.end();) {
        const int peer = it->first;
        const double t = it->second;
        ++it;
        if (now >= t) ForgetPeer(peer);
    }

    if (hosting || joined) {
        SteamNetworkingMessage_t* msgs[64];
        for (;;) {
            const int n = SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel(MSG, 0, msgs, 64);
            if (n <= 0) break;
            for (int i = 0; i < n; i++) {
                SteamNetworkingMessage_t* m = msgs[i];
                const uint64 who = IdOf(m->m_identityPeer);
                const uint8_t* p = (const uint8_t*)m->m_pData;
                std::vector<uint8_t> data(p, p + m->m_cbSize);
                SteamAPI_SteamNetworkingMessage_t_Release(m);
                if (data.empty() || data.size() > 64 * 1024) continue;
                if (hosting) {
                    if (!InLobby(who)) continue;  // not one of our players: ignore
                    auto it = peerOf.find(who);
                    int peer;
                    if (it == peerOf.end()) {
                        peer = nextPeer++;
                        peerOf[who] = peer;
                        idOf[peer] = who;
                        pending.push_back({EV_CONNECT, peer, {}, REASON_NONE});
                    } else {
                        peer = it->second;
                    }
                    if (kickAt.count(peer)) continue;
                    pending.push_back({EV_DATA, peer, std::move(data), REASON_NONE});
                } else if (who == host) {
                    pending.push_back({EV_DATA, 0, std::move(data), REASON_NONE});
                }
            }
            if (n < 64) break;
        }
    }
    for (auto& e : pending) out.push_back(std::move(e));
    pending.clear();
}

void Send(int peer, const std::vector<uint8_t>& d, bool reliable) {
    if (!steamOk || d.empty()) return;
    uint64 to = 0;
    if (hosting) {
        auto it = idOf.find(peer);
        if (it == idOf.end()) return;
        to = it->second;
    } else if (joined) {
        to = host;
    } else {
        return;
    }
    const int flags = (reliable ? k_nSteamNetworkingSend_ReliableNoNagle : k_nSteamNetworkingSend_UnreliableNoDelay)
              | k_nSteamNetworkingSend_AutoRestartBrokenSession;
    const SteamNetworkingIdentity i = Ident(to);
    SteamAPI_ISteamNetworkingMessages_SendMessageToUser(MSG, i, d.data(), (uint32)d.size(), flags, 0);
}

void Kick(int peer) {
    if (!steamOk || !hosting || !idOf.count(peer)) return;
    kickAt[peer] = Now() + 2.0;  // they leave the lobby themselves when they read the reason
}

void Close() {
    if (!steamOk) return;
    Reset();
    pending.clear();
}

bool Active() { return steamOk && (hosting || lobby); }

}  // namespace transport
