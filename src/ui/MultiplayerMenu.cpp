#include "ui/MultiplayerMenu.hpp"
#include "net/net_transport.hpp"
#include "game/Game.hpp"
#include "net/Client.hpp"
#include "net/Host.hpp"
#include "net/Multiplayer.hpp"
#include "save/Profile.hpp"
#include "ui/Widgets.hpp"

static int mpMode = 0;  // index into the mode buttons

static bool mpBotPopup = false;

static std::string mpCode;

void MenuMultiplayer(int sw, int sh) {
    const int perTeams[] = {1, 2, 3, 4, 12, 6};
    const char* labels[] = {"1V1", "2V2", "3V3", "4V4", "12V12", "FFA"};
    if (mpBotPopup) {
        Rectangle box{sw / 2.f - 280, sh / 2.f - 140, 560, 260};
        DrawRectangleRounded(box, 0.06f, 8, {28, 30, 45, 255});
        DrawRectangleRoundedLinesEx(box, 0.06f, 8, 2, {90, 100, 140, 255});
        TextC("FILL EMPTY SLOTS WITH BOTS?", sw / 2.f, box.y + 26, 24, WHITE);
        TextC(TextFormat("%s server", labels[mpMode]), sw / 2.f, box.y + 60, 16, LIGHTGRAY);
        bool ffa = mpMode == 5;
        if (Button({box.x + 30, box.y + 100, 240, 90}, "WITH BOTS", true, {40, 90, 50, 255})) { mpBotPopup = false; NetHost(perTeams[mpMode], ffa, true); }
        if (Button({box.x + 290, box.y + 100, 240, 90}, "PLAYERS ONLY", true, {40, 70, 130, 255})) { mpBotPopup = false; NetHost(perTeams[mpMode], ffa, false); }
        DrawText("Bots join empty slots so the\nmatch can start right away.", (int)box.x + 36, (int)box.y + 198, 13, GRAY);
        DrawText("Only real players. Needs at\nleast 2 people to start.", (int)box.x + 296, (int)box.y + 198, 13, GRAY);
        if (IsKeyPressed(KEY_ESCAPE)) mpBotPopup = false;
        return;
    }
    float x = 60, y = 96;
    DrawText("YOUR NAME", (int)x, (int)y, 16, LIGHTGRAY);
    if (TextBox({x, y + 22, 300, 40}, profile.name, 16, 1, false)) tbFocus = 0;
    if (tbFocus != 1 && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) SaveProfile();

    y = 196;
    DrawText("HOST A GAME", (int)x, (int)y, 26, {255, 200, 60, 255});
    DrawText("Your game runs the match while you play.\nNothing else needs to stay open.", (int)x, (int)y + 32, 14, GRAY);
    for (int i = 0; i < 6; i++) {
        Rectangle r{x + (i % 3) * 104, y + 78 + (i / 3) * 50, 96, 42};
        if (Button(r, labels[i], net.mode == 0, mpMode == i ? Color{90, 70, 30, 255} : Color{45, 50, 70, 255})) mpMode = i;
    }
    if (Button({x, y + 190, 304, 50}, "CREATE SERVER", net.mode == 0, {40, 90, 50, 255})) mpBotPopup = true;

    float jx = sw / 2.f + 20;
    DrawText("JOIN A GAME", (int)jx, 96, 26, {255, 200, 60, 255});
    DrawText("GAMES ON YOUR NETWORK", (int)jx, 136, 14, LIGHTGRAY);
    float ly = 158;
    if (net.lan.empty()) DrawText("Searching...", (int)jx, (int)ly + 6, 16, GRAY);
    for (size_t i = 0; i < net.lan.size() && i < 5; i++) {
        const LanGame& g = net.lan[i];
        Rectangle row{jx, ly + i * 46, sw / 2.f - 80, 40};
        DrawRectangleRounded(row, 0.2f, 6, {36, 40, 58, 255});
        DrawText(TextFormat("%s   %s   %d/%d%s", g.name.c_str(), g.mode.c_str(), g.players, g.cap, g.busy ? "   (in a match)" : ""),
                 (int)row.x + 12, (int)row.y + 11, 18, WHITE);
        if (Button({row.x + row.width - 100, row.y + 4, 92, 32}, g.secret < 0 ? "CODE" : "JOIN", net.mode == 0 && !g.busy && g.secret >= 0,
                   {40, 90, 50, 255}))
            NetJoin(g.ip, (uint32_t)g.secret);
    }
    float cy = 420;
    DrawText("JOIN WITH A CODE", (int)jx, (int)cy, 14, LIGHTGRAY);
    bool enter = TextBox({jx, cy + 22, 260, 44}, mpCode, 18, 2, true);
    if (Button({jx + 272, cy + 22, 110, 44}, "JOIN", net.mode == 0 && !mpCode.empty(), {40, 90, 50, 255}) || (enter && net.mode == 0)) {
        std::string ip;
        uint32_t sec;
        if (ParseCode(mpCode, ip, sec)) NetJoin(ip, sec);
        else net.status = "That code doesn't look right. It should look like 4KQ9Z-T2HX-M7PQ.";
    }
    DrawText("Ask the host for their code (shown on their room screen).\nGames from other networks need the code to join.", (int)jx, (int)cy + 74, 13, GRAY);
    if (!net.status.empty()) TextC(net.status.c_str(), sw / 2.f, sh - 60.f, 16, {255, 210, 120, 255});
    if (NetIsClient() && !net.inRoom && Button({sw / 2.f - 70, sh - 110.f, 140, 36}, "Cancel", true, {120, 40, 40, 255})) NetLeave();
}

void MenuRoom(int sw, int sh) {
    DrawRectangle(0, 0, sw, sh, {10, 12, 20, 225});
    Rectangle p{sw / 2.f - 400, 60, 800, (float)sh - 120};
    DrawRectangleRounded(p, 0.04f, 8, {28, 30, 45, 255});
    float x = p.x + 30, y = p.y + 24;
    std::string hostName = net.members.empty() ? "" : net.members[0].name;
    for (auto& ch : hostName) ch = (char)toupper((unsigned char)ch);
    DrawText(NetIsHost() ? "YOUR SERVER" : TextFormat("%s'S SERVER", hostName.c_str()), (int)x, (int)y, 30, {255, 200, 60, 255});
    DrawText(TextFormat("%s   |   %s", ModeName(net.perTeam, net.ffa).c_str(), net.bots ? "empty slots filled with bots" : "players only"),
             (int)x, (int)y + 40, 18, LIGHTGRAY);
    y += 86;
    DrawText(TextFormat("PLAYERS  %d / %d", (int)net.members.size(), NetCap()), (int)x, (int)y, 20, WHITE);
    for (size_t k = 0; k < net.members.size() && k < 10; k++) {
        float ry = y + 32 + k * 34;
        DrawRectangleRounded({x, ry, 320, 30}, 0.3f, 6, k == 0 ? Color{60, 52, 30, 255} : Color{40, 44, 64, 255});
        DrawText(net.members[k].name.c_str(), (int)x + 12, (int)ry + 6, 18, WHITE);
        if (k == 0) DrawText("HOST", (int)x + 266, (int)ry + 8, 14, GOLD);
    }
    if (net.members.size() > 10) DrawText(TextFormat("+%d more", (int)net.members.size() - 10), (int)x, (int)(y + 32 + 10 * 34), 16, GRAY);

    float rx = p.x + 400, ry = p.y + 110;
    if (NetIsHost()) {
        DrawText("INVITE FRIENDS", (int)rx, (int)ry, 20, WHITE);
        int st = transport::UpnpState();
        DrawText("OVER THE INTERNET", (int)rx, (int)ry + 34, 14, LIGHTGRAY);
        if (st == transport::UPNP_WORKING || st == transport::UPNP_IDLE) {
            DrawText("Opening a port on your router...", (int)rx, (int)ry + 56, 18, GRAY);
        } else if (st == transport::UPNP_OK) {
            std::string code = MakeCode(transport::UpnpExternalIP(), net.secret);
            DrawText(code.c_str(), (int)rx, (int)ry + 58, 26, {120, 220, 255, 255});
            if (Button({rx + 250, ry + 54, 110, 36}, "COPY", true)) { SetClipboardText(code.c_str()); Toast("Internet code copied"); }
        } else if (st == transport::UPNP_CGNAT) {
            DrawText("Your internet provider shares one address between\nmany homes (CGNAT), so friends outside your Wi-Fi\ncan't connect to you. Someone else can host instead.",
                     (int)rx, (int)ry + 56, 13, {255, 190, 120, 255});
        } else {
            DrawText(TextFormat("Your router didn't open the port automatically.\nTo play over the internet, forward UDP port %d\nto %s in your router settings, then share\nyour public IP address (search \"what is my IP\").",
                                NET_PORT, net.lanIP.empty() ? "this PC" : net.lanIP.c_str()),
                     (int)rx, (int)ry + 56, 13, {255, 190, 120, 255});
        }
        DrawText("ON THE SAME WI-FI", (int)rx, (int)ry + 140, 14, LIGHTGRAY);
        std::string lan = MakeCode(net.lanIP, net.secret);
        if (!lan.empty()) {
            DrawText(lan.c_str(), (int)rx, (int)ry + 162, 26, {150, 230, 160, 255});
            if (Button({rx + 250, ry + 158, 110, 36}, "COPY", true)) { SetClipboardText(lan.c_str()); Toast("Wi-Fi code copied"); }
        }
        DrawText("Friends on your Wi-Fi also see this game in their list.", (int)rx, (int)ry + 202, 13, GRAY);
        DrawText("Connections are encrypted. Only people with a code can join,\nand a new code is made each time you create a server.",
                 (int)rx, (int)ry + 232, 13, {150, 200, 150, 255});
        bool canStart = net.bots || net.members.size() >= 2;
        if (Button({p.x + p.width - 250, p.y + p.height - 74, 220, 52}, "START MATCH", canStart, {40, 90, 50, 255})) NetHostStartMatch();
        if (!canStart) DrawText("Players only: waiting for at least 2 players", (int)(p.x + p.width - 430), (int)(p.y + p.height - 96), 13, GRAY);
    } else {
        int dots = (int)(GetTime() * 2) % 4;
        DrawText(TextFormat("Waiting for the host to start the match%.*s", dots, "..."), (int)rx, (int)ry, 18, LIGHTGRAY);
    }
    if (Button({x, p.y + p.height - 74, 200, 52}, NetIsHost() ? "CLOSE SERVER" : "LEAVE", true, {120, 40, 40, 255})) {
        NetLeave();
        game.menu = MENU_HUB_MP;
    }
}
