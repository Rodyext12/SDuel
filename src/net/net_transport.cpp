#include "net/net_transport.hpp"

#include <steam/steam_api.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>

// How it fits together:
//  - The host creates a Steam lobby. The lobby is only the "room list" entry and the member list; the
//    lobby's data holds what the games list shows (host name, mode, players, in a match or not).
//  - Joining a game means joining its lobby. Once we're in, we talk to the lobby owner (the host)
//    with ISteamNetworkingMessages, which goes peer to peer when it can and through Valve's relay
//    servers when routers get in the way.
//  - Leaving the lobby, or the host's lobby disappearing, is how disconnects are noticed.

namespace transport {

// Every lobby we create carries this tag. App 480 is shared by lots of test projects,
// so the games list only shows lobbies with our tag.
static const char* GAME_TAG_KEY = "sd_game";
static const char* GAME_TAG = "sniperduels-2";
static const AppId_t TEST_APP_ID = 480;

static bool steamOk = false;

static SteamNetworkingIdentity Ident(CSteamID id) {
    SteamNetworkingIdentity i;
    i.SetSteamID(id);
    return i;
}

class Net {
public:
    // Shared
    CSteamID lobby;
    bool hosting = false, joined = false;
    std::vector<Event> pending;
    uint64_t joinRequest = 0;

    // Host side
    int hostState = HOST_IDLE;
    int maxPlayers = 2;
    std::map<uint64_t, int> peerOf;      // Steam account -> peer id
    std::map<int, CSteamID> idOf;        // peer id -> Steam account
    std::map<int, double> kickAt;        // peers we're dropping, and when to close the session
    std::map<uint64_t, double> waiting;  // session requests from people Steam hasn't listed in the lobby yet
    int nextPeer = 1;

    // Client side
    CSteamID host;

    // Games list
    bool searching = false;
    std::vector<CSteamID> publicLobbies;
    std::map<uint64_t, CSteamID> friendLobbies;  // lobby -> the friend in it

    CCallResult<Net, LobbyCreated_t> createCall;
    CCallResult<Net, LobbyEnter_t> enterCall;
    CCallResult<Net, LobbyMatchList_t> listCall;

    void OnCreated(LobbyCreated_t* r, bool ioFail) {
        if (!hosting) {  // closed before Steam answered
            if (!ioFail && r->m_eResult == k_EResultOK) SteamMatchmaking()->LeaveLobby(CSteamID(r->m_ulSteamIDLobby));
            return;
        }
        if (ioFail || r->m_eResult != k_EResultOK) { hostState = HOST_FAILED; return; }
        lobby = CSteamID(r->m_ulSteamIDLobby);
        SteamMatchmaking()->SetLobbyData(lobby, GAME_TAG_KEY, GAME_TAG);
        hostState = HOST_READY;
    }

    void OnEntered(LobbyEnter_t* r, bool ioFail) {
        if (hosting || !lobby.IsValid() || r->m_ulSteamIDLobby != lobby.ConvertToUint64()) return;
        if (ioFail || r->m_EChatRoomEnterResponse != k_EChatRoomEnterResponseSuccess) {
            uint32 resp = ioFail ? (uint32)k_EChatRoomEnterResponseError : r->m_EChatRoomEnterResponse;
            int why = resp == k_EChatRoomEnterResponseFull ? REASON_LOBBY_FULL
                    : resp == k_EChatRoomEnterResponseNotAllowed ? REASON_NOT_JOINABLE  // the host closed it during a match
                    : REASON_JOIN_FAILED;
            Drop(why);
            return;
        }
        if (strcmp(SteamMatchmaking()->GetLobbyData(lobby, GAME_TAG_KEY), GAME_TAG) != 0) { Drop(REASON_NOT_OURS); return; }
        host = SteamMatchmaking()->GetLobbyOwner(lobby);
        joined = true;
        pending.push_back({EV_CONNECT, 0, {}, REASON_NONE});
    }

    void OnList(LobbyMatchList_t* r, bool ioFail) {
        searching = false;
        publicLobbies.clear();
        if (ioFail) return;
        for (uint32 i = 0; i < r->m_nLobbiesMatching; i++) publicLobbies.push_back(SteamMatchmaking()->GetLobbyByIndex(i));
    }

    // A friend clicked "Join Game" on us in Steam, or we accepted an invite.
    STEAM_CALLBACK(Net, OnJoinRequested, GameLobbyJoinRequested_t) { joinRequest = pParam->m_steamIDLobby.ConvertToUint64(); }

    // Someone joined or left the lobby.
    STEAM_CALLBACK(Net, OnChatUpdate, LobbyChatUpdate_t) {
        if (!lobby.IsValid() || pParam->m_ulSteamIDLobby != lobby.ConvertToUint64()) return;
        if (!BChatMemberStateChangeRemoved(pParam->m_rgfChatMemberStateChange)) return;
        CSteamID who(pParam->m_ulSteamIDUserChanged);
        if (hosting) {
            auto it = peerOf.find(who.ConvertToUint64());
            if (it == peerOf.end()) return;
            int peer = it->second;
            ForgetPeer(peer);
            pending.push_back({EV_DISCONNECT, peer, {}, REASON_NONE});
        } else if (joined && who == host) {
            Drop(REASON_HOST_LEFT);
        }
    }

    // Steam asks whether we want to talk to someone. Only people in our lobby get through.
    STEAM_CALLBACK(Net, OnSessionRequest, SteamNetworkingMessagesSessionRequest_t) {
        CSteamID who = pParam->m_identityRemote.GetSteamID();
        if (hosting) {
            // The lobby's member list can lag a moment behind their first packet, so give them a few seconds.
            if (InLobby(who)) SteamNetworkingMessages()->AcceptSessionWithUser(pParam->m_identityRemote);
            else waiting[who.ConvertToUint64()] = Now() + 5.0;
        } else if (joined && who == host) {
            SteamNetworkingMessages()->AcceptSessionWithUser(pParam->m_identityRemote);
        }
    }

    STEAM_CALLBACK(Net, OnSessionFailed, SteamNetworkingMessagesSessionFailed_t) {
        CSteamID who = pParam->m_info.m_identityRemote.GetSteamID();
        if (hosting) {
            auto it = peerOf.find(who.ConvertToUint64());
            if (it == peerOf.end()) return;
            int peer = it->second;
            ForgetPeer(peer);
            pending.push_back({EV_DISCONNECT, peer, {}, REASON_NONE});
        } else if (joined && who == host) {
            Drop(REASON_TIMEOUT);
        }
    }

    static double Now() { return (double)SteamNetworkingUtils()->GetLocalTimestamp() / 1e6; }

    bool InLobby(CSteamID who) {
        if (!lobby.IsValid()) return false;
        int n = SteamMatchmaking()->GetNumLobbyMembers(lobby);
        for (int i = 0; i < n; i++) if (SteamMatchmaking()->GetLobbyMemberByIndex(lobby, i) == who) return true;
        return false;
    }

    void ForgetPeer(int peer) {
        auto it = idOf.find(peer);
        if (it == idOf.end()) return;
        SteamNetworkingMessages()->CloseSessionWithUser(Ident(it->second));
        peerOf.erase(it->second.ConvertToUint64());
        idOf.erase(it);
        kickAt.erase(peer);
    }

    // Client: leave and tell the game why.
    void Drop(int why) {
        bool wasJoined = joined || lobby.IsValid();
        Reset();
        if (wasJoined) pending.push_back({EV_DISCONNECT, 0, {}, why});
    }

    void Reset() {
        if (lobby.IsValid()) SteamMatchmaking()->LeaveLobby(lobby);
        for (auto& kv : idOf) SteamNetworkingMessages()->CloseSessionWithUser(Ident(kv.second));
        if (host.IsValid()) SteamNetworkingMessages()->CloseSessionWithUser(Ident(host));
        lobby = CSteamID();
        host = CSteamID();
        hosting = joined = false;
        hostState = HOST_IDLE;
        peerOf.clear();
        idOf.clear();
        kickAt.clear();
        waiting.clear();
        nextPeer = 1;
    }
};

static Net* N = nullptr;

bool Init() {
    // Without steam_appid.txt Steam doesn't know which game this is; App 480 is Valve's public test app.
    if (FILE* f = fopen("steam_appid.txt", "r")) fclose(f);
    else if (FILE* w = fopen("steam_appid.txt", "w")) { fprintf(w, "%u", TEST_APP_ID); fclose(w); }

    steamOk = SteamAPI_Init();
    if (!steamOk) return false;
    SteamNetworkingUtils()->InitRelayNetworkAccess();  // start finding relay servers now so the first connection is quick
    N = new Net();
    return true;
}

bool Available() { return steamOk; }

void Shutdown() {
    if (!steamOk) return;
    Close();
    delete N;
    N = nullptr;
    SteamAPI_Shutdown();
    steamOk = false;
}

std::string SteamName() { return steamOk ? SteamFriends()->GetPersonaName() : ""; }

bool Host(int maxPlayers, bool friendsOnly) {
    if (!steamOk) return false;
    Close();
    N->hosting = true;
    N->hostState = HOST_CREATING;
    N->maxPlayers = std::max(2, maxPlayers);
    N->createCall.Set(SteamMatchmaking()->CreateLobby(friendsOnly ? k_ELobbyTypeFriendsOnly : k_ELobbyTypePublic, N->maxPlayers),
                      N, &Net::OnCreated);
    return true;
}

int HostState() { return steamOk ? N->hostState : HOST_FAILED; }

void SetLobbyInfo(const LobbyInfo& info, bool joinable) {
    if (!steamOk || !N->hosting || !N->lobby.IsValid()) return;
    ISteamMatchmaking* mm = SteamMatchmaking();
    // Steam only sends changes, so setting the same values every frame costs nothing.
    mm->SetLobbyData(N->lobby, "name", info.name.c_str());
    mm->SetLobbyData(N->lobby, "mode", info.mode.c_str());
    mm->SetLobbyData(N->lobby, "players", std::to_string(info.players).c_str());
    mm->SetLobbyData(N->lobby, "cap", std::to_string(info.cap).c_str());
    mm->SetLobbyData(N->lobby, "busy", info.busy ? "1" : "0");
    mm->SetLobbyJoinable(N->lobby, joinable);
}

void InviteFriends() {
    if (steamOk && N->lobby.IsValid()) SteamFriends()->ActivateGameOverlayInviteDialog(N->lobby);
}

bool Connect(uint64_t lobbyId) {
    if (!steamOk || lobbyId == 0) return false;
    Close();
    N->lobby = CSteamID((uint64)lobbyId);
    N->enterCall.Set(SteamMatchmaking()->JoinLobby(N->lobby), N, &Net::OnEntered);
    return true;
}

void RefreshLobbies() {
    if (!steamOk) return;
    if (!N->searching) {
        ISteamMatchmaking* mm = SteamMatchmaking();
        mm->AddRequestLobbyListStringFilter(GAME_TAG_KEY, GAME_TAG, k_ELobbyComparisonEqual);
        mm->AddRequestLobbyListDistanceFilter(k_ELobbyDistanceFilterWorldwide);
        mm->AddRequestLobbyListResultCountFilter(30);
        N->listCall.Set(mm->RequestLobbyList(), N, &Net::OnList);
        N->searching = true;
    }
    // Friends' games, including friends-only ones that the public search doesn't return.
    N->friendLobbies.clear();
    ISteamFriends* fr = SteamFriends();
    int n = fr->GetFriendCount(k_EFriendFlagImmediate);
    for (int i = 0; i < n; i++) {
        CSteamID f = fr->GetFriendByIndex(i, k_EFriendFlagImmediate);
        FriendGameInfo_t g;
        if (!fr->GetFriendGamePlayed(f, &g) || g.m_gameID.AppID() != TEST_APP_ID || !g.m_steamIDLobby.IsValid()) continue;
        N->friendLobbies[g.m_steamIDLobby.ConvertToUint64()] = f;
        SteamMatchmaking()->RequestLobbyData(g.m_steamIDLobby);  // the answer fills in GetLobbyData below
    }
}

bool Searching() { return steamOk && N->searching; }

static bool ReadLobby(CSteamID id, LobbyInfo& out) {
    ISteamMatchmaking* mm = SteamMatchmaking();
    if (strcmp(mm->GetLobbyData(id, GAME_TAG_KEY), GAME_TAG) != 0) return false;
    out.name = mm->GetLobbyData(id, "name");
    out.mode = mm->GetLobbyData(id, "mode");
    out.players = atoi(mm->GetLobbyData(id, "players"));
    out.cap = atoi(mm->GetLobbyData(id, "cap"));
    out.busy = strcmp(mm->GetLobbyData(id, "busy"), "1") == 0;
    return !out.name.empty();
}

void Lobbies(std::vector<Found>& out) {
    out.clear();
    if (!steamOk) return;
    std::set<uint64_t> seen;
    for (auto& kv : N->friendLobbies) {
        Found f;
        if (!ReadLobby(CSteamID((uint64)kv.first), f.info)) continue;
        f.id = kv.first;
        f.fromFriend = true;
        f.friendName = SteamFriends()->GetFriendPersonaName(kv.second);
        out.push_back(f);
        seen.insert(kv.first);
    }
    for (CSteamID id : N->publicLobbies) {
        if (seen.count(id.ConvertToUint64())) continue;
        Found f;
        if (!ReadLobby(id, f.info)) continue;
        f.id = id.ConvertToUint64();
        out.push_back(f);
    }
}

uint64_t TakeJoinRequest() {
    if (!steamOk) return 0;
    uint64_t id = N->joinRequest;
    N->joinRequest = 0;
    return id;
}

void Poll(std::vector<Event>& out) {
    if (!steamOk) return;
    SteamAPI_RunCallbacks();

    // A client also notices the host leaving if lobby ownership moves to someone else.
    if (!N->hosting && N->joined && SteamMatchmaking()->GetLobbyOwner(N->lobby) != N->host) N->Drop(REASON_HOST_LEFT);

    // Close sessions with kicked players once the goodbye message has had time to arrive.
    double now = Net::Now();
    for (auto it = N->waiting.begin(); it != N->waiting.end();) {
        CSteamID who((uint64)it->first);
        if (N->hosting && N->InLobby(who)) { SteamNetworkingMessages()->AcceptSessionWithUser(Ident(who)); it = N->waiting.erase(it); }
        else if (now > it->second) it = N->waiting.erase(it);
        else ++it;
    }
    for (auto it = N->kickAt.begin(); it != N->kickAt.end();) {
        int peer = it->first;
        double t = it->second;
        ++it;
        if (now >= t) N->ForgetPeer(peer);
    }

    if (N->hosting || N->joined) {
        SteamNetworkingMessage_t* msgs[64];
        for (;;) {
            int n = SteamNetworkingMessages()->ReceiveMessagesOnChannel(0, msgs, 64);
            if (n <= 0) break;
            for (int i = 0; i < n; i++) {
                SteamNetworkingMessage_t* m = msgs[i];
                CSteamID who = m->m_identityPeer.GetSteamID();
                const uint8_t* p = (const uint8_t*)m->m_pData;
                std::vector<uint8_t> data(p, p + m->m_cbSize);
                m->Release();
                if (data.empty() || data.size() > 64 * 1024) continue;
                if (N->hosting) {
                    if (!N->InLobby(who)) continue;  // not one of our players: ignore
                    auto it = N->peerOf.find(who.ConvertToUint64());
                    int peer;
                    if (it == N->peerOf.end()) {
                        peer = N->nextPeer++;
                        N->peerOf[who.ConvertToUint64()] = peer;
                        N->idOf[peer] = who;
                        N->pending.push_back({EV_CONNECT, peer, {}, REASON_NONE});
                    } else {
                        peer = it->second;
                    }
                    if (N->kickAt.count(peer)) continue;
                    N->pending.push_back({EV_DATA, peer, std::move(data), REASON_NONE});
                } else if (who == N->host) {
                    N->pending.push_back({EV_DATA, 0, std::move(data), REASON_NONE});
                }
            }
            if (n < 64) break;
        }
    }
    for (auto& e : N->pending) out.push_back(std::move(e));
    N->pending.clear();
}

void Send(int peer, const std::vector<uint8_t>& d, bool reliable) {
    if (!steamOk || d.empty()) return;
    CSteamID to;
    if (N->hosting) {
        auto it = N->idOf.find(peer);
        if (it == N->idOf.end()) return;
        to = it->second;
    } else if (N->joined) {
        to = N->host;
    } else {
        return;
    }
    int flags = (reliable ? k_nSteamNetworkingSend_ReliableNoNagle : k_nSteamNetworkingSend_UnreliableNoDelay)
              | k_nSteamNetworkingSend_AutoRestartBrokenSession;
    SteamNetworkingMessages()->SendMessageToUser(Ident(to), d.data(), (uint32)d.size(), flags, 0);
}

void Kick(int peer) {
    if (!steamOk || !N->hosting || !N->idOf.count(peer)) return;
    N->kickAt[peer] = Net::Now() + 2.0;  // they leave the lobby themselves when they read the reason
}

void Close() {
    if (!steamOk) return;
    N->Reset();
    N->pending.clear();
}

bool Active() { return steamOk && (N->hosting || N->lobby.IsValid()); }

}  // namespace transport
