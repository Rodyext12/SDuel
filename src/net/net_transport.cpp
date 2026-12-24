#include "net/net_transport.hpp"

#include <enet/enet.h>
#include <miniupnpc.h>
#include <upnpcommands.h>

extern "C" {
#include "monocypher.h"
}

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <random>
#include <thread>

namespace transport {

// --- Crypto helpers ------------------------------------------------------------------------------
static const uint8_t PK_HELLO = 0xA1;    // handshake: client's public key
static const uint8_t PK_WELCOME = 0xA2;  // handshake: host's public key
static const uint8_t PK_BADCODE = 0xA3;  // host: your key didn't work (wrong code)
static const uint8_t PK_SEALED = 0xE1;   // encrypted game message
static const size_t MAX_PACKET = 64 * 1024;

static void SecureRandom(uint8_t* out, size_t n) {
    std::random_device rd;  // OS random source (BCryptGenRandom on Windows, /dev/urandom elsewhere)
    for (size_t i = 0; i < n; i += 4) {
        uint32_t v = rd();
        for (size_t k = 0; k < 4 && i + k < n; k++) out[i + k] = (uint8_t)(v >> (8 * k));
    }
}

uint32_t RandomSecret() {
    uint8_t b[4];
    SecureRandom(b, 4);
    uint32_t v = (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
    return v & 0x3FFFFFFF;  // 30 bits = 6 code characters
}

static double Now() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

struct Session {
    int stage = 0;  // 0 = no keys yet, 1 = keys made, 2 = their first message decrypted fine (game knows about them)
    uint8_t sk[32], pk[32];
    uint8_t ktx[32], krx[32];
    uint64_t sendCtr = 0, rxMax = 0, rxWin = 0;
    double started = 0;
    std::string ip;
    bool badCode = false;
};

static uint8_t g_psk[32];  // room key derived from the code's secret

static void DerivePsk(uint32_t secret) {
    uint8_t msg[20] = {'S', 'n', 'i', 'p', 'e', 'r', 'D', 'u', 'e', 'l', 's', '-', 'r', 'o', 'o', 'm'};
    for (int k = 0; k < 4; k++) msg[16 + k] = (uint8_t)(secret >> (8 * k));
    crypto_blake2b(g_psk, 32, msg, sizeof msg);
}

// Both sides end up with the same two keys only if they used the same room secret.
static void DeriveKeys(Session& s, const uint8_t peerPk[32], bool isServer) {
    uint8_t shared[32], msg[96], k[64];
    crypto_x25519(shared, s.sk, peerPk);
    memcpy(msg, shared, 32);
    memcpy(msg + 32, isServer ? peerPk : s.pk, 32);   // client key first
    memcpy(msg + 64, isServer ? s.pk : peerPk, 32);
    crypto_blake2b_keyed(k, 64, g_psk, 32, msg, sizeof msg);
    memcpy(isServer ? s.krx : s.ktx, k, 32);          // client -> host key
    memcpy(isServer ? s.ktx : s.krx, k + 32, 32);     // host -> client key
    crypto_wipe(shared, sizeof shared);
    crypto_wipe(msg, sizeof msg);
    crypto_wipe(k, sizeof k);
    crypto_wipe(s.sk, sizeof s.sk);
    s.stage = 1;
}

static void NewKeys(Session& s) {
    SecureRandom(s.sk, 32);
    crypto_x25519_public_key(s.pk, s.sk);
    s.started = Now();
}

static std::vector<uint8_t> Seal(Session& s, const std::vector<uint8_t>& plain) {
    std::vector<uint8_t> out(1 + 8 + 16 + plain.size());
    uint64_t ctr = ++s.sendCtr;
    out[0] = PK_SEALED;
    for (int k = 0; k < 8; k++) out[1 + k] = (uint8_t)(ctr >> (8 * k));
    uint8_t nonce[24] = {0};
    memcpy(nonce, &out[1], 8);
    crypto_aead_lock(&out[25], &out[9], s.ktx, nonce, &out[0], 9, plain.data(), plain.size());
    return out;
}

// Returns false if the packet was forged, damaged, or is a replay of an old one.
static bool Open(Session& s, const uint8_t* p, size_t n, std::vector<uint8_t>& plain) {
    if (n < 25 || p[0] != PK_SEALED) return false;
    uint64_t ctr = 0;
    for (int k = 0; k < 8; k++) ctr |= (uint64_t)p[1 + k] << (8 * k);
    if (ctr == 0) return false;
    if (ctr <= s.rxMax) {  // older than the newest packet: only allowed once, within the last 64
        uint64_t back = s.rxMax - ctr;
        if (back >= 64 || (s.rxWin >> back) & 1) return false;
    }
    uint8_t nonce[24] = {0};
    memcpy(nonce, p + 1, 8);
    plain.resize(n - 25);
    if (crypto_aead_unlock(plain.data(), p + 9, s.krx, nonce, p, 9, p + 25, n - 25) != 0) return false;
    if (ctr > s.rxMax) {
        uint64_t shift = ctr - s.rxMax;
        s.rxWin = shift >= 64 ? 1 : (s.rxWin << shift) | 1;
        s.rxMax = ctr;
    } else {
        s.rxWin |= 1ull << (s.rxMax - ctr);
    }
    return true;
}

// --- Connections ---------------------------------------------------------------------------------
static ENetHost* g_host = nullptr;
static ENetPeer* g_server = nullptr;  // client side
static bool g_isServer = false;
static int g_nextId = 1;
static std::vector<ENetPeer*> g_peers;   // server side, index = id
static std::map<int, Session> g_sess;    // server: per client; client: [0] = server
static std::map<std::string, std::vector<double>> g_failures;  // ip -> times of failed handshakes

bool Init() { return enet_initialize() == 0; }
void Shutdown() {
    Close();
    DiscClose();
    UpnpStop();
    enet_deinitialize();
}

static void RawSend(ENetPeer* p, const std::vector<uint8_t>& d, bool reliable) {
    ENetPacket* pk = enet_packet_create(d.data(), d.size(), reliable ? ENET_PACKET_FLAG_RELIABLE : 0);
    enet_peer_send(p, reliable ? 0 : 1, pk);
}

static std::string IpOf(ENetPeer* p) {
    char ip[64] = {0};
    enet_address_get_host_ip(&p->address, ip, sizeof ip);
    return ip;
}

static bool Blocked(const std::string& ip) {
    auto it = g_failures.find(ip);
    if (it == g_failures.end()) return false;
    double now = Now();
    auto& v = it->second;
    v.erase(std::remove_if(v.begin(), v.end(), [&](double t) { return now - t > 60.0; }), v.end());
    return v.size() >= 5;
}

bool Host(int port, int maxPeers, uint32_t secret) {
    Close();
    ENetAddress a;
    a.host = ENET_HOST_ANY;
    a.port = (enet_uint16)port;
    g_host = enet_host_create(&a, (size_t)maxPeers, 2, 0, 0);
    if (!g_host) return false;
    g_host->maximumPacketSize = MAX_PACKET;
    g_host->maximumWaitingData = 4 * MAX_PACKET;
    g_isServer = true;
    g_peers.assign(1, nullptr);
    g_nextId = 1;
    DerivePsk(secret);
    return true;
}

bool Connect(const std::string& ip, int port, uint32_t secret) {
    Close();
    g_host = enet_host_create(nullptr, 1, 2, 0, 0);
    if (!g_host) return false;
    g_host->maximumPacketSize = MAX_PACKET;
    g_host->maximumWaitingData = 4 * MAX_PACKET;
    ENetAddress a;
    if (enet_address_set_host_ip(&a, ip.c_str()) != 0 && enet_address_set_host(&a, ip.c_str()) != 0) {
        Close();
        return false;
    }
    a.port = (enet_uint16)port;
    g_server = enet_host_connect(g_host, &a, 2, 0);
    if (!g_server) { Close(); return false; }
    g_isServer = false;
    DerivePsk(secret);
    return true;
}

static int PeerId(ENetPeer* p) { return (int)(intptr_t)p->data; }

static void DropPeer(int id, ENetPeer* p, bool now) {
    if (now) enet_peer_disconnect_now(p, 0);
    else enet_peer_disconnect_later(p, 0);
    g_sess.erase(id);
    if (id > 0 && id < (int)g_peers.size()) g_peers[id] = nullptr;
}

void Poll(std::vector<Event>& out) {
    if (!g_host) return;
    ENetEvent ev;
    while (g_host && enet_host_service(g_host, &ev, 0) > 0) {
        switch (ev.type) {
            case ENET_EVENT_TYPE_CONNECT: {
                if (g_isServer) {
                    std::string ip = IpOf(ev.peer);
                    if (Blocked(ip)) { enet_peer_disconnect_now(ev.peer, 0); break; }
                    int id = g_nextId++;
                    ev.peer->data = (void*)(intptr_t)id;
                    if ((int)g_peers.size() <= id) g_peers.resize(id + 1, nullptr);
                    g_peers[id] = ev.peer;
                    enet_peer_timeout(ev.peer, 0, 4000, 8000);
                    Session& s = g_sess[id];
                    NewKeys(s);
                    s.ip = ip;
                } else {
                    Session& s = g_sess[0];
                    s = Session{};
                    NewKeys(s);
                    std::vector<uint8_t> hello(33);
                    hello[0] = PK_HELLO;
                    memcpy(&hello[1], s.pk, 32);
                    RawSend(g_server, hello, true);
                }
            } break;
            case ENET_EVENT_TYPE_RECEIVE: {
                const uint8_t* d = ev.packet->data;
                size_t n = ev.packet->dataLength;
                int id = g_isServer ? PeerId(ev.peer) : 0;
                auto it = g_sess.find(id);
                if (it != g_sess.end() && n > 0 && n <= MAX_PACKET) {
                    Session& s = it->second;
                    if (g_isServer) {
                        if (s.stage == 0 && d[0] == PK_HELLO && n == 33) {
                            DeriveKeys(s, d + 1, true);
                            std::vector<uint8_t> w(33);
                            w[0] = PK_WELCOME;
                            memcpy(&w[1], s.pk, 32);
                            RawSend(ev.peer, w, true);
                        } else if (s.stage >= 1 && d[0] == PK_SEALED) {
                            std::vector<uint8_t> plain;
                            if (Open(s, d, n, plain)) {
                                if (s.stage == 1) { s.stage = 2; out.push_back({EV_CONNECT, id, {}}); }
                                out.push_back({EV_DATA, id, std::move(plain)});
                            } else if (s.stage == 1) {
                                // First message didn't decrypt: they don't have the right code.
                                g_failures[s.ip].push_back(Now());
                                std::vector<uint8_t> bad(1, PK_BADCODE);
                                RawSend(ev.peer, bad, true);
                                DropPeer(id, ev.peer, false);
                            }  // after that, a packet that won't decrypt is just thrown away
                        }
                    } else {
                        if (s.stage == 0 && d[0] == PK_WELCOME && n == 33) {
                            DeriveKeys(s, d + 1, false);
                            s.stage = 2;
                            out.push_back({EV_CONNECT, 0, {}});
                        } else if (d[0] == PK_BADCODE) {
                            s.badCode = true;
                        } else if (s.stage == 2 && d[0] == PK_SEALED) {
                            std::vector<uint8_t> plain;
                            if (Open(s, d, n, plain)) out.push_back({EV_DATA, 0, std::move(plain)});
                        }
                    }
                }
                enet_packet_destroy(ev.packet);
            } break;
            case ENET_EVENT_TYPE_DISCONNECT: {
                int id = g_isServer ? PeerId(ev.peer) : 0;
                auto it = g_sess.find(id);
                bool verified = it != g_sess.end() && it->second.stage == 2;
                int reason = (!g_isServer && it != g_sess.end() && it->second.badCode) ? REASON_BAD_CODE : REASON_NONE;
                if (g_isServer && id > 0 && id < (int)g_peers.size()) g_peers[id] = nullptr;
                if (!g_isServer) g_server = nullptr;
                g_sess.erase(id);
                if (verified || !g_isServer) out.push_back({EV_DISCONNECT, id, {}, reason});
            } break;
            default: break;
        }
    }
    // Drop connections that never finish the handshake, so they can't hold a slot open.
    if (g_isServer) {
        double now = Now();
        for (int id = 1; id < (int)g_peers.size(); id++) {
            auto it = g_sess.find(id);
            if (g_peers[id] && it != g_sess.end() && it->second.stage < 2 && now - it->second.started > 5.0) {
                g_failures[it->second.ip].push_back(now);
                DropPeer(id, g_peers[id], true);
            }
        }
    }
}

void Send(int peer, const std::vector<uint8_t>& d, bool reliable) {
    if (!g_host || d.empty()) return;
    ENetPeer* p = g_isServer ? (peer > 0 && peer < (int)g_peers.size() ? g_peers[peer] : nullptr) : g_server;
    auto it = g_sess.find(g_isServer ? peer : 0);
    if (!p || it == g_sess.end() || it->second.stage < 1) return;  // never send anything unencrypted
    RawSend(p, Seal(it->second, d), reliable);
}

void Kick(int peer) {
    if (g_isServer && peer > 0 && peer < (int)g_peers.size() && g_peers[peer]) DropPeer(peer, g_peers[peer], false);
}

void Close() {
    if (!g_host) return;
    if (g_isServer) {
        for (ENetPeer* p : g_peers) if (p) enet_peer_disconnect(p, 0);
    } else if (g_server) {
        enet_peer_disconnect(g_server, 0);
    }
    enet_host_flush(g_host);
    enet_host_destroy(g_host);
    g_host = nullptr;
    g_server = nullptr;
    g_peers.clear();
    for (auto& kv : g_sess) { crypto_wipe(kv.second.sk, 32); crypto_wipe(kv.second.ktx, 32); crypto_wipe(kv.second.krx, 32); }
    g_sess.clear();
    crypto_wipe(g_psk, sizeof g_psk);
}

bool Active() { return g_host != nullptr; }

// --- LAN discovery -------------------------------------------------------------------------------
static ENetSocket g_disc = ENET_SOCKET_NULL;
static const char* QUERY = "SNIPERDUELS?";

static void SetBuf(ENetBuffer& b, void* data, size_t len) {
    b.data = data;
    b.dataLength = len;
}

// Is this address on a home/office network (or on the same local subnet as us)?
static bool IsLocalAddress(const ENetAddress& a) {
    const uint8_t* b = (const uint8_t*)&a.host;  // network byte order
    if (b[0] == 10 || b[0] == 127) return true;
    if (b[0] == 172 && b[1] >= 16 && b[1] <= 31) return true;
    if (b[0] == 192 && b[1] == 168) return true;
    if (b[0] == 169 && b[1] == 254) return true;
    unsigned x, y, z, w;
    std::string me = LocalIP();
    return sscanf(me.c_str(), "%u.%u.%u.%u", &x, &y, &z, &w) == 4 && b[0] == x && b[1] == y && b[2] == z;
}

bool DiscHostOpen(int port) {
    DiscClose();
    g_disc = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
    if (g_disc == ENET_SOCKET_NULL) return false;
    enet_socket_set_option(g_disc, ENET_SOCKOPT_REUSEADDR, 1);
    enet_socket_set_option(g_disc, ENET_SOCKOPT_NONBLOCK, 1);
    ENetAddress a;
    a.host = ENET_HOST_ANY;
    a.port = (enet_uint16)port;
    if (enet_socket_bind(g_disc, &a) != 0) { DiscClose(); return false; }
    return true;
}

void DiscHostPoll(const std::string& localReply, const std::string& otherReply) {
    if (g_disc == ENET_SOCKET_NULL) return;
    for (int k = 0; k < 16; k++) {
        char buf[256];
        ENetBuffer b;
        SetBuf(b, buf, sizeof buf - 1);
        ENetAddress from;
        int n = enet_socket_receive(g_disc, &from, &b, 1);
        if (n <= 0) break;
        buf[n] = 0;
        if (strncmp(buf, QUERY, strlen(QUERY)) == 0) {
            const std::string& reply = IsLocalAddress(from) ? localReply : otherReply;
            ENetBuffer r;
            SetBuf(r, (void*)reply.data(), reply.size());
            enet_socket_send(g_disc, &from, &r, 1);
        }
    }
}

void DiscClientOpen() {
    if (g_disc != ENET_SOCKET_NULL) return;
    g_disc = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
    if (g_disc == ENET_SOCKET_NULL) return;
    enet_socket_set_option(g_disc, ENET_SOCKOPT_NONBLOCK, 1);
    enet_socket_set_option(g_disc, ENET_SOCKOPT_BROADCAST, 1);
    ENetAddress a;
    a.host = ENET_HOST_ANY;
    a.port = 0;
    enet_socket_bind(g_disc, &a);
}

void DiscClientQuery(int port) {
    if (g_disc == ENET_SOCKET_NULL) return;
    ENetAddress to;
    to.host = ENET_HOST_BROADCAST;
    to.port = (enet_uint16)port;
    ENetBuffer b;
    SetBuf(b, (void*)QUERY, strlen(QUERY));
    enet_socket_send(g_disc, &to, &b, 1);
    enet_address_set_host_ip(&to, "127.0.0.1");  // a game hosted on this same PC
    enet_socket_send(g_disc, &to, &b, 1);
}

void DiscClientPoll(std::vector<Found>& out) {
    if (g_disc == ENET_SOCKET_NULL) return;
    for (int k = 0; k < 32; k++) {
        char buf[512];
        ENetBuffer b;
        SetBuf(b, buf, sizeof buf - 1);
        ENetAddress from;
        int n = enet_socket_receive(g_disc, &from, &b, 1);
        if (n <= 0) break;
        buf[n] = 0;
        char ip[64] = {0};
        enet_address_get_host_ip(&from, ip, sizeof ip);
        out.push_back({ip, buf});
    }
}

void DiscClose() {
    if (g_disc != ENET_SOCKET_NULL) enet_socket_destroy(g_disc);
    g_disc = ENET_SOCKET_NULL;
}

// --- UPnP ----------------------------------------------------------------------------------------
static std::atomic<int> g_upnp{UPNP_IDLE};
static std::thread g_upnpThread;
static std::mutex g_upnpMx;
static std::string g_extIP, g_upnpLan;
static UPNPUrls g_urls;
static IGDdatas g_igd;
static bool g_mapped = false, g_haveUrls = false;
static int g_upnpPort = 0;

static void UpnpWork(int port) {
    int err = 0;
    UPNPDev* devs = upnpDiscover(2000, nullptr, nullptr, 0, 0, 2, &err);
    if (!devs) { g_upnp = UPNP_FAILED; return; }
    char lan[64] = {0}, wan[64] = {0};
    int r = UPNP_GetValidIGD(devs, &g_urls, &g_igd, lan, sizeof lan, wan, sizeof wan);
    freeUPNPDevlist(devs);
    if (r == UPNP_NO_IGD) { g_upnp = UPNP_FAILED; return; }
    g_haveUrls = true;
    if (r != UPNP_CONNECTED_IGD) { g_upnp = r == UPNP_PRIVATEIP_IGD ? UPNP_CGNAT : UPNP_FAILED; return; }
    char ext[64] = {0};
    UPNP_GetExternalIPAddress(g_urls.controlURL, g_igd.first.servicetype, ext);
    char ps[16];
    snprintf(ps, sizeof ps, "%d", port);
    int m = UPNP_AddPortMapping(g_urls.controlURL, g_igd.first.servicetype, ps, ps, lan, "Sniper Duels", "UDP", nullptr, "0");
    {
        std::lock_guard<std::mutex> lk(g_upnpMx);
        g_extIP = ext;
        g_upnpLan = lan;
    }
    if (m == UPNPCOMMAND_SUCCESS) {
        g_mapped = true;
        g_upnp = UPNP_OK;
    } else {
        g_upnp = UPNP_FAILED;
    }
}

void UpnpStart(int port) {
    UpnpStop();
    g_upnpPort = port;
    g_upnp = UPNP_WORKING;
    g_upnpThread = std::thread(UpnpWork, port);
}

int UpnpState() { return g_upnp.load(); }

std::string UpnpExternalIP() {
    std::lock_guard<std::mutex> lk(g_upnpMx);
    return g_extIP;
}

void UpnpStop() {
    if (g_upnpThread.joinable()) g_upnpThread.join();
    if (g_mapped) {
        char ps[16];
        snprintf(ps, sizeof ps, "%d", g_upnpPort);
        UPNP_DeletePortMapping(g_urls.controlURL, g_igd.first.servicetype, ps, "UDP", nullptr);
        g_mapped = false;
    }
    if (g_haveUrls) { FreeUPNPUrls(&g_urls); g_haveUrls = false; }
    g_upnp = UPNP_IDLE;
}

std::string LocalIP() {
    {
        std::lock_guard<std::mutex> lk(g_upnpMx);
        if (!g_upnpLan.empty()) return g_upnpLan;
    }
    std::string res;
    ENetSocket s = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
    if (s == ENET_SOCKET_NULL) return res;
    ENetAddress a;
    enet_address_set_host_ip(&a, "8.8.8.8");
    a.port = 53;
    if (enet_socket_connect(s, &a) == 0) {
        ENetAddress me;
        char ip[64] = {0};
        if (enet_socket_get_address(s, &me) == 0 && enet_address_get_host_ip(&me, ip, sizeof ip) == 0) res = ip;
    }
    enet_socket_destroy(s);
    if (res == "0.0.0.0") res.clear();
    return res;
}

bool ValidIP(const std::string& ip) {
    ENetAddress a;
    return enet_address_set_host_ip(&a, ip.c_str()) == 0;
}

}  // namespace transport
