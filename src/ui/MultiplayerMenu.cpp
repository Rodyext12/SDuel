// The Multiplayer tab and the room screen.

#include "MultiplayerMenu.hpp"

#include "../core/Version.hpp"
#include "../game/Game.hpp"
#include "../net/Client.hpp"
#include "../net/Host.hpp"
#include "../net/Multiplayer.hpp"
#include "../net/net_transport.hpp"
#include "../save/Profile.hpp"
#include "Widgets.hpp"

// --- Multiplayer tab ---
static int mpMode = 0;  // index into the mode buttons

static bool mpBotPopup = false;

static bool mpFriendsOnly = false;

bool MenuMultiplayerPopupOpen() { return mpBotPopup; }

void MenuMultiplayer(int sw, int sh) {
    const int perTeams[] = {1, 2, 3, 4, 12, 6};
    const char* labels[] = {"1V1", "2V2", "3V3", "4V4", "12V12", "FFA"};
    const bool steam = transport::Available();
    if (mpBotPopup) {
        const Rectangle box{sw / 2.f - 280, sh / 2.f - 140, 560, 260};
        DrawRectangleRounded(box, 0.06f, 8, {28, 30, 45, 255});
        DrawRectangleRoundedLinesEx(box, 0.06f, 8, 2, {90, 100, 140, 255});
        TextC("FILL EMPTY SLOTS WITH BOTS?", sw / 2.f, box.y + 26, 24, WHITE);
        TextC(TextFormat("%s game, %s", labels[mpMode], mpFriendsOnly ? "friends only" : "public"), sw / 2.f, box.y + 60, 16, LIGHTGRAY);
        const bool ffa = mpMode == 5;
        if (Button({box.x + 30, box.y + 100, 240, 90}, "WITH BOTS", true, {40, 90, 50, 255})) { mpBotPopup = false; NetHost(perTeams[mpMode], ffa, true, mpFriendsOnly); }
        if (Button({box.x + 290, box.y + 100, 240, 90}, "PLAYERS ONLY", true, {40, 70, 130, 255})) { mpBotPopup = false; NetHost(perTeams[mpMode], ffa, false, mpFriendsOnly); }
        DrawText("Bots join empty slots so the\nmatch can start right away.", (int)box.x + 36, (int)box.y + 198, 13, GRAY);
        DrawText("Only real players. Needs at\nleast 2 people to start.", (int)box.x + 296, (int)box.y + 198, 13, GRAY);
        if (UiBack()) mpBotPopup = false;
        return;
    }
    float x = 60, y = 96;
    DrawText("YOUR NAME", (int)x, (int)y, 16, LIGHTGRAY);
    if (TextBox({x, y + 22, 300, 40}, profile.name, 16, 1, false)) tbFocus = 0;
    if (tbFocus != 1 && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) SaveProfile();
    if (profile.name.empty() && steam) DrawText(TextFormat("Leave empty to use your Steam name (%s)", transport::SteamName().c_str()), (int)x, (int)y + 66, 12, GRAY);

    y = 196;
    DrawText("HOST A GAME", (int)x, (int)y, 26, {255, 200, 60, 255});
    DrawText("Your game runs the match while you play.\nNothing else needs to stay open.", (int)x, (int)y + 32, 14, GRAY);
    for (int i = 0; i < 6; i++) {
        const Rectangle r{x + (i % 3) * 104, y + 78 + (i / 3) * 50, 96, 42};
        if (Button(r, labels[i], net.mode == 0, mpMode == i ? Color{90, 70, 30, 255} : Color{45, 50, 70, 255})) mpMode = i;
    }
    DrawText("WHO CAN JOIN", (int)x, (int)y + 184, 14, LIGHTGRAY);
    if (Button({x, y + 204, 120, 38}, "PUBLIC", net.mode == 0, !mpFriendsOnly ? Color{90, 70, 30, 255} : Color{45, 50, 70, 255})) mpFriendsOnly = false;
    if (Button({x + 124, y + 204, 180, 38}, "FRIENDS ONLY", net.mode == 0, mpFriendsOnly ? Color{90, 70, 30, 255} : Color{45, 50, 70, 255})) mpFriendsOnly = true;
    DrawText(mpFriendsOnly ? "Only your Steam friends (and people you invite) can join." : "Anyone can find it in the games list.",
             (int)x, (int)y + 248, 13, GRAY);
    if (Button({x, y + 274, 304, 50}, "CREATE GAME", net.mode == 0 && steam, {40, 90, 50, 255})) mpBotPopup = true;

    const float jx = sw / 2.f + 20, jw = sw / 2.f - 80;
    DrawText("JOIN A GAME", (int)jx, 96, 26, {255, 200, 60, 255});
    const char* yourVersion = TextFormat("YOUR VERSION  %s", VersionString().c_str());
    DrawText(yourVersion, (int)(jx + jw - MeasureText(yourVersion, 12)), 104, 12, GRAY);
    if (!steam) {
        DrawText("Steam isn't running.\n\nOnline play goes through Steam, so open Steam,\nsign in, then restart Bolt & Blade.\n\nPlaying against bots works without it.",
                 (int)jx, 140, 16, {255, 190, 120, 255});
    } else {
        DrawText("OPEN GAMES", (int)jx, 136, 14, LIGHTGRAY);
        if (Button({jx + jw - 110, 128, 110, 28}, transport::Searching() ? "..." : "REFRESH", net.mode == 0 && !transport::Searching())) {
            net.listT = 0;
        }
        const float ly = 164;
        if (net.games.empty()) {
            DrawText(transport::Searching() ? "Looking for games..." : "No open games right now.\nHost one, or ask a friend to invite you.", (int)jx, (int)ly + 6, 16, GRAY);
        }
        for (size_t i = 0; i < net.games.size() && i < 8; i++) {
            const transport::Found& g = net.games[i];
            const Rectangle row{jx, ly + i * 46, jw, 40};
            DrawRectangleRounded(row, 0.2f, 6, g.fromFriend ? Color{40, 52, 48, 255} : Color{36, 40, 58, 255});
            std::string label = TextFormat("%s   %s   %d/%d", g.info.name.c_str(), g.info.mode.c_str(), g.info.players, g.info.cap);
            if (g.fromFriend) label += "   FRIEND";
            if (g.info.busy) label += "   (in a match)";
            // Only games running exactly the same version can be joined (see core/Version.hpp).
            const bool sameVersion = SameVersion(g.info.version, g.info.build);
            DrawText(label.c_str(), (int)row.x + 12, (int)row.y + (sameVersion ? 11 : 4), 18, WHITE);
            if (!sameVersion) {
                const std::string theirs = g.info.version.empty() ? "an older version" : g.info.version + " (" + g.info.build + ")";
                DrawText(TextFormat("different version: %s", theirs.c_str()), (int)row.x + 12, (int)row.y + 24, 12, {255, 140, 120, 255});
            }
            const bool full = g.info.players >= g.info.cap && g.info.cap > 0;
            const char* joinLabel = !sameVersion ? "VERSION" : full ? "FULL" : "JOIN";
            if (Button({row.x + row.width - 100, row.y + 4, 92, 32}, joinLabel, net.mode == 0 && !g.info.busy && !full && sameVersion, {40, 90, 50, 255}))
                NetJoin(g.id, g.info.name + "'s game");
        }
        DrawText("Friends can also invite you from their room screen, or you can\nright-click them in your Steam friends list and pick \"Join Game\"\nwhile Bolt & Blade is open.",
                 (int)jx, sh - 170, 13, GRAY);
    }
    if (!net.status.empty()) TextC(net.status.c_str(), sw / 2.f, sh - 60.f, 16, {255, 210, 120, 255});
    if (NetIsClient() && !net.inRoom && Button({sw / 2.f - 70, sh - 110.f, 140, 36}, "Cancel", true, {120, 40, 40, 255})) NetLeave();
}

// --- Room screen ---
void MenuRoom(int sw, int sh) {
    DrawRectangle(0, 0, sw, sh, {10, 12, 20, 225});
    const Rectangle p{sw / 2.f - 400, 60, 800, (float)sh - 120};
    DrawRectangleRounded(p, 0.04f, 8, {28, 30, 45, 255});
    float x = p.x + 30, y = p.y + 24;
    std::string hostName = net.members.empty() ? "" : net.members[0].name;
    for (auto& ch : hostName) ch = (char)toupper((unsigned char)ch);
    DrawText(NetIsHost() ? "YOUR GAME" : TextFormat("%s'S GAME", hostName.c_str()), (int)x, (int)y, 30, {255, 200, 60, 255});
    DrawText(TextFormat("%s room   |   %s", ModeName(net.roomPerTeam, net.roomFfa).c_str(), net.bots ? "empty slots filled with bots" : "players only"),
             (int)x, (int)y + 40, 18, LIGHTGRAY);
    DrawText(TextFormat("Version %s: everyone in this room has the same one", VersionString().c_str()), (int)x, (int)y + 64, 12, GRAY);
    y += 86;
    DrawText(TextFormat("PLAYERS  %d / %d", (int)net.members.size(), NetCap()), (int)x, (int)y, 20, WHITE);
    for (size_t k = 0; k < net.members.size() && k < 10; k++) {
        const float ry = y + 32 + k * 34;
        DrawRectangleRounded({x, ry, 320, 30}, 0.3f, 6, k == 0 ? Color{60, 52, 30, 255} : Color{40, 44, 64, 255});
        DrawText(net.members[k].name.c_str(), (int)x + 12, (int)ry + 6, 18, WHITE);
        if (k == 0) DrawText("HOST", (int)x + 266, (int)ry + 8, 14, GOLD);
    }
    if (net.members.size() > 10) DrawText(TextFormat("+%d more", (int)net.members.size() - 10), (int)x, (int)(y + 32 + 10 * 34), 16, GRAY);

    const float rx = p.x + 400, ry = p.y + 110;
    if (NetIsHost()) {
        const bool ready = transport::HostState() == transport::HOST_READY;
        DrawText("INVITE FRIENDS", (int)rx, (int)ry, 20, WHITE);
        if (!ready) {
            DrawText("Setting up your game on Steam...", (int)rx, (int)ry + 36, 16, GRAY);
        } else {
            if (Button({rx, ry + 34, 260, 44}, "INVITE FROM STEAM", true, {40, 70, 130, 255})) transport::InviteFriends();
            DrawText("Opens the Steam overlay so you can pick friends.\nIf it doesn't open, friends can right-click you in\ntheir Steam friends list and pick \"Join Game\"\n(with Bolt & Blade already open).",
                     (int)rx, (int)ry + 88, 13, GRAY);
            DrawText(net.friendsOnly ? "FRIENDS ONLY: hidden from the public games list." : "PUBLIC: anyone can find this game in their list.",
                     (int)rx, (int)ry + 166, 13, LIGHTGRAY);
        }
        DrawText("Everything goes through Steam: no router setup, and\nthe connection is encrypted. Only players in your\nSteam lobby can send anything to your game.",
                 (int)rx, (int)ry + 206, 13, {150, 200, 150, 255});
        const bool canStart = ready && (net.bots || net.members.size() >= 2);
        if (Button({p.x + p.width - 250, p.y + p.height - 74, 220, 52}, TextFormat("START %s", ModeName(net.roomPerTeam, net.roomFfa).c_str()),
                   canStart, {40, 90, 50, 255}))
            NetHostStartMatchMode(net.roomPerTeam, net.roomFfa);
        if (ready && !canStart) DrawText("Players only: waiting for at least 2 players", (int)(p.x + p.width - 430), (int)(p.y + p.height - 96), 13, GRAY);
    } else {
        DrawText("IN THE LOBBY", (int)rx, (int)ry, 20, WHITE);
        DrawText("Walk around with everyone. When the whole room\nstands on the same pad, that mode starts\n(the host can also start the room's mode here).",
                 (int)rx, (int)ry + 34, 14, LIGHTGRAY);
    }
    if (Button({p.x + p.width / 2 - 110, p.y + p.height - 74, 220, 52}, "BACK TO LOBBY", true, {45, 50, 70, 255})) {
        game.menu = MENU_NONE;
        DisableCursor();
    }
    if (Button({x, p.y + p.height - 74, 200, 52}, NetIsHost() ? "CLOSE GAME" : "LEAVE", true, {120, 40, 40, 255})) {
        NetLeave();
        game.menu = MENU_HUB_MP;
    }
}
