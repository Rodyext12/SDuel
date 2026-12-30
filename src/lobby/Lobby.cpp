// The lobby: walking around, the duel pads, the armory, and the name tags and room panel.

#include "Lobby.hpp"

#include "../core/Utils.hpp"
#include "../game/Fighter.hpp"
#include "../game/Game.hpp"
#include "../game/PlayerInput.hpp"
#include "../net/Multiplayer.hpp"
#include "../range/Range.hpp"
#include "../render/Characters.hpp"
#include "../render/Scene.hpp"
#include "../render/WeaponModels.hpp"
#include "../save/Profile.hpp"
#include "../skins/Skins.hpp"
#include "../ui/Menus.hpp"
#include "../ui/MultiplayerMenu.hpp"
#include "../ui/Widgets.hpp"
#include "../world/World.hpp"

// --- Settings and helpers ---
static const float PAD_TIME = 2.f;  // standing on a pad this long starts it (offline)

static bool Online() { return net.mode != 0 && net.inRoom; }

// Which member of the room I am (the host is always 0).
static int MyIndex() { return NetIsHost() ? 0 : net.myIndex; }

// --- The armory ---
// Online it takes turns showing everyone's loadout.
static const float ARMORY_SHOW_TIME = 5.f;   // seconds on each player before moving to the next
static const float ARMORY_NEAR = 5.5f;       // close enough to flip through it with E
static int armoryShow = 0;                   // which member it's showing
static float armoryT = 0;                    // how long it has been showing them

struct ArmoryEntry { std::string name; Loadout loadout; bool host = false, me = false, known = true; };

static int ArmoryCount() { return Online() ? std::max(1, (int)net.members.size()) : 1; }

static ArmoryEntry ArmoryShowing() {
    ArmoryEntry e;
    const int n = ArmoryCount();
    if (armoryShow >= n) armoryShow = 0;
    if (!Online() || net.members.empty() || armoryShow == MyIndex()) {
        e.name = PlayerName(); e.loadout = MyLoadout(); e.me = true; e.host = !Online() || NetIsHost();
        return e;
    }
    const NetMember& m = net.members[armoryShow];
    e.name = m.name; e.loadout = m.loadout; e.host = armoryShow == 0; e.known = m.hasLoadout;
    return e;
}

static bool NearArmory() { return !game.f.empty() && Vector2Length({game.f[0].pos.x, game.f[0].pos.z}) < ARMORY_NEAR; }

// juno: yes you can stand here staring at your own skin forever. no one will judge you. (I will.)
static void UpdateArmory(float dt) {
    const int n = ArmoryCount();
    armoryT += dt;
    const bool next = n > 1 && game.menu == MENU_NONE && NearArmory() &&
                      (IsKeyPressed(KEY_E) || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT)));
    if (next || (n > 1 && armoryT >= ARMORY_SHOW_TIME)) { armoryShow = (armoryShow + 1) % n; armoryT = 0; }
    if (armoryShow >= n) { armoryShow = 0; armoryT = 0; }
}

// --- Update ---
void UpdateLobby(float dt) {
    UpdateArmory(dt);
    const bool pad = IsGamepadAvailable(0);
    const bool start = pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT);
    const bool select = pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_LEFT);
    if (game.menu == MENU_ROOM) {   // the room panel (invites, start, leave): Esc, Tab, R or B closes it
        if (UiBack() || IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_R) || start || select) { game.menu = MENU_NONE; DisableCursor(); }
        return;
    }
    if (game.menu == MENU_PAUSE) {  // the lobby's pause menu: Esc, Start or B closes it
        if (UiBack() || start) { game.menu = MENU_NONE; DisableCursor(); }
        return;
    }
    if (game.menu != MENU_NONE) {   // Cases / Inventory / Multiplayer / Settings
        if (MenuMultiplayerPopupOpen()) { return; }  // Esc/B closes the popup first
        if (MenuCharmPickerOpen()) { return; }       // and the charm picker in the inventory
        if (IsKeyPressed(KEY_TAB) || UiBack() || start || select) {
            game.menu = MENU_NONE;
            DisableCursor();
            SaveProfile();
        }
        return;
    }
    if (IsKeyPressed(KEY_ESCAPE) || start) {
        game.menu = MENU_PAUSE;
        EnableCursor();
        return;
    }
    if (IsKeyPressed(KEY_TAB) || select) {
        game.menu = MENU_HUB_CASES;
        EnableCursor();
        return;
    }
    if (Online() && (IsKeyPressed(KEY_R) || (pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP)))) {
        game.menu = MENU_ROOM;
        EnableCursor();
        return;
    }
    Fighter& me = game.f[0];
    PlayerLook(me);
    PlayerMove(me, dt, false);
    const int on = PadAt(me.pos);
    if (on != game.padIndex) { game.padIndex = on; game.padT = PAD_TIME; }
    if (on < 0) return;
    // Online, the match pads are shared: the host starts one when everyone stands on it (net/Host.cpp).
    // The range is just for you, so it still works on your own.
    if (Online() && pads[on].perTeam != 0) return;
    game.padT -= dt;
    if (game.padT <= 0) {
        if (pads[on].perTeam == 0) { StartRange(); }
        else { StartMatch(pads[on].perTeam, pads[on].ffa); }
    }
}

// --- Drawing ---
// The "BOLT & BLADE" sign on the back wall, drawn once into a texture.
static Texture2D TitleTexture() {
    static Texture2D tex{};
    if (tex.id == 0) {
        Image img = ImageTextEx(GetFontDefault(), "BOLT & BLADE", 40, 4, WHITE);
        tex = LoadTextureFromImage(img);
        UnloadImage(img);
        SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    }
    return tex;
}

// A flat textured quad on a wall facing +z, centred on c.
static void WallSign(Texture2D tex, Vector3 c, float w, float h, Color tint) {
    rlSetTexture(tex.id);
    rlBegin(RL_QUADS);
    rlColor4ub(tint.r, tint.g, tint.b, tint.a);
    rlTexCoord2f(0, 1); rlVertex3f(c.x - w / 2, c.y - h / 2, c.z);
    rlTexCoord2f(1, 1); rlVertex3f(c.x + w / 2, c.y - h / 2, c.z);
    rlTexCoord2f(1, 0); rlVertex3f(c.x + w / 2, c.y + h / 2, c.z);
    rlTexCoord2f(0, 0); rlVertex3f(c.x - w / 2, c.y + h / 2, c.z);
    rlEnd();
    rlSetTexture(0);
}

// A glowing strip on the floor from a to b.
static void FloorStrip(Vector2 a, Vector2 b, float width, Color c) {
    const Vector2 d = Vector2Subtract(b, a);
    const float len = Vector2Length(d);
    rlPushMatrix();
    rlTranslatef((a.x + b.x) / 2, 0.006f, (a.y + b.y) / 2);
    rlRotatef(atan2f(d.x, d.y) * RAD2DEG, 0, 1, 0);
    DrawCubeS({0, 0, 0}, width, 0.004f, len, c);
    rlPopMatrix();
}

// A ring of short segments lying flat, turning slowly.
static void FloorRing(Vector3 c, float r, int segs, float spin, float thick, Color col) {
    for (int i = 0; i < segs; i++) {
        const float a = spin + i * 2 * PI / segs;
        rlPushMatrix();
        rlTranslatef(c.x + sinf(a) * r, c.y, c.z + cosf(a) * r);
        rlRotatef(a * RAD2DEG + 90, 0, 1, 0);
        DrawCubeS({0, 0, 0}, 2 * PI * r / segs * 0.6f, 0.02f, thick, col);
        rlPopMatrix();
    }
}

static void DrawPads(float t) {
    const int sharedPad = Online() ? net.padIndex : -1;
    for (size_t i = 0; i < pads.size(); i++) {
        const Pad& p = pads[i];
        const bool mine = (int)i == game.padIndex, counting = (int)i == sharedPad || (mine && (!Online() || p.perTeam == 0));
        const float glow = counting ? 1.f : mine ? 0.95f : 0.72f + 0.08f * sinf(t * 2.f + i);
        // Lane from the middle of the room to the pad.
        const Vector2 dir = Vector2Normalize({p.pos.x, p.pos.z});
        FloorStrip(Vector2Scale(dir, 2.4f), Vector2Add({p.pos.x, p.pos.z}, Vector2Scale(dir, -1.45f)), 0.14f, Fade(p.col, 0.55f));
        // The pad: dark base, glowing top, a spinning ring of lights around the edge.
        DrawCylinder(p.pos, 1.38f, 1.42f, 0.12f, 40, {38, 42, 58, 255});
        DrawCylinder({p.pos.x, 0.12f, p.pos.z}, 1.12f, 1.12f, 0.03f, 40, Shade(p.col, glow));
        DrawCylinder({p.pos.x, 0.15f, p.pos.z}, 0.55f, 0.55f, 0.005f, 32, Shade(p.col, glow * 1.15f));
        FloorRing({p.pos.x, 0.135f, p.pos.z}, 1.26f, 18, t * (counting ? 2.4f : 0.6f) + i, 0.06f, Shade(p.col, 1.2f));
        // A hologram ring hovering above it.
        const float bob = 0.08f * sinf(t * 1.6f + i);
        DrawCylinderWires({p.pos.x, 2.25f + bob, p.pos.z}, 0.75f, 0.75f, 0.02f, 32, Fade(p.col, 0.7f));
        DrawCylinderWires({p.pos.x, 2.45f + bob, p.pos.z}, 0.55f, 0.55f, 0.02f, 32, Fade(p.col, 0.5f));
        DrawCubeS({p.pos.x, 3.62f, LOBBY_R - 0.12f}, 2.6f, 0.12f, 0.18f, p.col);   // colour strip on the sign
    }
}

// See-through things go last, after everything solid, so they don't hide what's behind them.
static void DrawGlassAndLight() {
    const int sharedPad = Online() ? net.padIndex : -1;
    for (size_t i = 0; i < pads.size(); i++) {   // pad countdown: a column of light that fills up
        const Pad& p = pads[i];
        const bool mine = (int)i == game.padIndex;
        const bool counting = (int)i == sharedPad || (mine && (!Online() || p.perTeam == 0));
        if (!counting) continue;
        const float fill = (int)i == sharedPad ? 1.f - net.padT / 3.f : 1.f - game.padT / PAD_TIME;
        DrawCylinder({p.pos.x, 0.15f, p.pos.z}, 1.1f, 1.1f, 0.1f + 2.4f * Clamp(fill, 0.f, 1.f), 40, Fade(p.col, 0.2f));
    }
    DrawCylinder({0, 0.98f, 0}, 1.04f, 1.04f, 1.6f, 32, Fade({180, 220, 255, 255}, 0.08f));  // the armory's glass case
    DrawCylinderWires({0, 0.98f, 0}, 1.04f, 1.04f, 1.6f, 16, Fade(WHITE, 0.25f));
    DrawCylinder({0, 0.98f, 0}, 0.1f, 1.1f, 4.6f, 24, Fade({255, 240, 200, 255}, 0.05f));    // its spotlight
}

// The armory in the middle of the room: a player's equipped rifle and knife, turning on a pedestal under a
// spotlight. Each new player's weapons pop in.
static void DrawArmory(float t) {
    const ArmoryEntry show = ArmoryShowing();
    const float k = Clamp(armoryT / 0.35f, 0.f, 1.f);
    const float pop = Online() && ArmoryCount() > 1 ? 1.f - (1.f - k) * (1.f - k) * (1.f - k) : 1.f;   // ease out
    const Skin *rifle = show.loadout.Rifle(), *knife = show.loadout.Knife();
    const int charm = show.loadout.charm;
    FloorRing({0, 0.012f, 0}, 2.25f, 40, -t * 0.25f, 0.06f, {255, 200, 60, 255});
    FloorRing({0, 0.012f, 0}, 2.05f, 60, t * 0.15f, 0.03f, {255, 200, 60, 140});
    DrawCylinder({0, 0, 0}, 1.05f, 1.15f, 0.9f, 32, {40, 44, 58, 255});
    DrawCylinder({0, 0.9f, 0}, 1.1f, 1.1f, 0.08f, 32, {255, 200, 60, 255});
    if (!WeaponModelsLoaded()) return;
    rlPushMatrix();   // the rifle, turning
    rlTranslatef(0, 1.85f, 0);
    rlRotatef(t * 28.f, 0, 1, 0);
    rlScalef(1.3f * pop, 1.3f * pop, 1.3f * pop);
    rlTranslatef(0, 0, 0.98f);
    DrawSniperModel(rifle, {0.05f, 0.025f, -0.78f}, {0, -0.085f, -0.86f}, {34, 35, 39, 255});
    if (charm >= 0) {   // its charm, swaying a little under the sling loop
        for (int i = 1; i <= 4; i++) DrawSphere({-0.07f, 0.02f - 0.017f * i, -0.97f}, 0.005f, {200, 200, 208, 255});
        rlPushMatrix();
        rlTranslatef(-0.07f, 0.02f - 0.073f, -0.97f);
        rlScalef(1.8f, 1.8f, 1.8f);
        rlRotatef(sinf(t * 1.7f) * 12.f, 0, 0, 1);
        DrawCharmModel(charm);
        rlPopMatrix();
    }
    rlPopMatrix();
    rlPushMatrix();   // the knife, turning the other way below it
    rlTranslatef(0, 1.35f, 0);
    rlRotatef(-t * 40.f, 0, 1, 0);
    rlRotatef(90, 0, 1, 0);
    rlScalef(2.2f * pop, 2.2f * pop, 2.2f * pop);
    rlTranslatef(0, 0, 0.12f);
    DrawKnifeModelMesh(knife);
    rlPopMatrix();
}

void DrawLobby3D(Camera3D& cam) {
    BeginMode3D(cam);
    DrawWorld();
    const float t = (float)GetTime();
    DrawPads(t);
    DrawArmory(t);
    WallSign(TitleTexture(), {0, 4.3f, -LOBBY_R + 0.04f}, 9.6f, 1.25f, {255, 200, 60, 255});
    // Everyone else in the room, walking around.
    if (Online())
        for (size_t k = 0; k < net.members.size(); k++)
            if ((int)k != MyIndex() && net.members[k].inLobby) DrawFighter(net.members[k].avatar);
    DrawGlassAndLight();
    EndMode3D();
}

// --- HUD: name tags, the armory label and the room panel ---
static bool OnScreen(Vector3 p, const Camera3D& cam) {
    return Vector3DotProduct(Vector3Subtract(p, cam.position), Vector3Subtract(cam.target, cam.position)) > 0;
}

// Online: who's in the room, top left.
static void DrawRoomPanel(int sw) {
    (void)sw;
    const int n = (int)net.members.size();
    const float x = 16, y = 58, w = 260, h = 66.f + n * 22;
    DrawRectangleRounded({x, y, w, h}, 0.12f, 8, {20, 22, 30, 205});
    std::string host = n ? net.members[0].name : "";
    const char* title = NetIsHost() ? "YOUR LOBBY" : TextFormat("%s'S LOBBY", host.c_str());
    DrawText(title, (int)x + 12, (int)y + 10, 16, {255, 200, 60, 255});
    DrawText(TextFormat("%d / %d players   %s", n, NetCap(), net.bots ? "bots fill" : "players only"), (int)x + 12, (int)y + 30, 12, LIGHTGRAY);
    for (int k = 0; k < n; k++) {
        const NetMember& m = net.members[k];
        const float ry = y + 50 + k * 22;
        const bool here = k == MyIndex() ? game.screen == SCR_LOBBY : m.inLobby;
        DrawCircle((int)x + 18, (int)ry + 8, 4, here ? Color{90, 220, 120, 255} : Color{120, 120, 130, 255});
        DrawText(m.name.c_str(), (int)x + 30, (int)ry + 1, 15, k == MyIndex() ? Color{255, 230, 150, 255} : WHITE);
        if (k == 0) DrawText("HOST", (int)(x + w - 48), (int)ry + 3, 12, GOLD);
    }
    DrawText(IsGamepadAvailable(0) ? "Y  ROOM / INVITE FRIENDS" : "R  ROOM / INVITE FRIENDS", (int)x + 12, (int)(y + h - 18), 12, GRAY);
}

void DrawLobbyHUD(Camera3D& cam, int sw, int sh) {
    const bool online = Online();
    for (size_t i = 0; i < pads.size(); i++) {
        const Pad& pd = pads[i];
        const Vector3 lp = {pd.pos.x, 2.95f, LOBBY_R - 0.3f};
        if (!OnScreen(lp, cam)) { continue; }
        const Vector2 s = GetWorldToScreen(lp, cam);
        TextC(pd.label, s.x, s.y - 16, 24, WHITE);
        TextC(pd.ffa ? "6 PLAYERS" : pd.perTeam == 0 ? "SENS TEST" : TextFormat("%d VS %d", pd.perTeam, pd.perTeam), s.x, s.y + 12, 11, pd.col);
        // Online: how many are standing on each pad, and whether the room fits that mode.
        if (online && pd.perTeam != 0) {
            int count = PadAt(game.f[0].pos) == (int)i ? 1 : 0;
            for (size_t k = 0; k < net.members.size(); k++)
                if ((int)k != MyIndex() && net.members[k].inLobby && PadAt(net.members[k].avatar.pos) == (int)i) count++;
            const Vector3 hp = {pd.pos.x, 2.75f, pd.pos.z};
            if (OnScreen(hp, cam)) {
                const Vector2 h = GetWorldToScreen(hp, cam);
                const bool fits = (int)net.members.size() <= PadCap((int)i);
                TextC(fits ? TextFormat("%d / %d", count, (int)net.members.size()) : "TOO MANY", h.x, h.y, 16, fits ? WHITE : Color{255, 120, 110, 255});
            }
        }
    }
    // Name tags over everyone else.
    if (online)
        for (size_t k = 0; k < net.members.size(); k++) {
            const NetMember& m = net.members[k];
            if ((int)k == MyIndex() || !m.inLobby) continue;
            const Vector3 head = {m.avatar.pos.x, m.avatar.pos.y + m.avatar.eyeH + 0.55f, m.avatar.pos.z};
            if (!OnScreen(head, cam) || Vector3Distance(head, cam.position) > 30) continue;
            const Vector2 s = GetWorldToScreen(head, cam);
            // The name, and under it the rifle skin they have on.
            const Skin* rs = m.hasLoadout ? m.loadout.Rifle() : nullptr;
            const char* gun = !m.hasLoadout ? "" : rs ? CATALOG[rs->cat].name : "Default rifle";
            const int tw = std::max(MeasureText(m.name.c_str(), 16), MeasureText(gun, 11));
            const float th = m.hasLoadout ? 38.f : 24.f;
            DrawRectangleRounded({s.x - tw / 2.f - 8, s.y - 4, tw + 16.f, th}, 0.4f, 6, {20, 22, 30, 180});
            TextC(m.name.c_str(), s.x, s.y, 16, k == 0 ? GOLD : WHITE);
            if (m.hasLoadout) TextC(gun, s.x, s.y + 19, 11, rs ? RARITY_COLOR[CATALOG[rs->cat].rarity] : LIGHTGRAY);
        }
    // The armory's label: whose loadout it is, and what's in it.
    const Vector3 al = {0, 2.9f, 0};   // the top of the spotlight, above the glass case: the box hangs above it
    if (OnScreen(al, cam) && Vector3Distance(al, cam.position) < 14) {
        Vector2 s = GetWorldToScreen(al, cam);
        s.y -= 70;   // the box's middle, so its bottom edge sits at the anchor and the weapons stay in view
        const ArmoryEntry show = ArmoryShowing();
        const int n = ArmoryCount();
        const Skin *rs = show.loadout.Rifle(), *ks = show.loadout.Knife();
        const int ch = show.loadout.charm;
        const char* who = show.me ? (n > 1 ? TextFormat("%s (YOU)", show.name.c_str()) : show.name.c_str()) : show.name.c_str();
        const float pw = std::max(190.f, (float)MeasureText(who, 18) + 40), ph = 112.f + (n > 1 ? 16 : 0);
        DrawRectangleRounded({s.x - pw / 2, s.y - 62, pw, ph}, 0.18f, 8, {20, 22, 30, 170});
        TextC("ARMORY", s.x, s.y - 54, 14, {255, 200, 60, 255});
        TextC(who, s.x, s.y - 36, 18, show.host && Online() ? GOLD : WHITE);
        if (!show.known) {
            TextC("loading loadout...", s.x, s.y - 8, 13, GRAY);
        } else {
            TextC(rs ? CATALOG[rs->cat].name : "Default rifle", s.x, s.y - 12, 13, rs ? RARITY_COLOR[CATALOG[rs->cat].rarity] : LIGHTGRAY);
            TextC(ks ? CATALOG[ks->cat].name : "Default knife", s.x, s.y + 4, 13, ks ? RARITY_COLOR[CATALOG[ks->cat].rarity] : LIGHTGRAY);
            TextC(ch >= 0 ? TextFormat("Charm: %s", CHARMS[ch].name) : "No charm", s.x, s.y + 20, 13,
                  ch >= 0 ? RARITY_COLOR[CHARMS[ch].rarity] : GRAY);
        }
        if (n > 1) {   // one dot per player, the lit one is who's showing
            const float gap = 14, x0 = s.x - gap * (n - 1) / 2.f;
            for (int i = 0; i < n; i++)
                DrawCircle((int)(x0 + gap * i), (int)s.y + 40, i == armoryShow ? 4.f : 3.f,
                           i == armoryShow ? Color{255, 200, 60, 255} : Color{110, 114, 130, 255});
            if (NearArmory()) TextC(IsGamepadAvailable(0) ? "X  NEXT PLAYER" : "E  NEXT PLAYER", s.x, s.y + 52, 11, LIGHTGRAY);
        }
    }

    TextC("BOLT & BLADE", 120, 18, 28, {255, 200, 60, 255});
    DrawRectangleRounded({(float)sw - 190, 16, 170, 36}, 0.5f, 8, {20, 22, 30, 200});
    TextC(TextFormat("%d COINS", profile.coins), sw - 105.f, 26, 18, GOLD);
    if (online) DrawRoomPanel(sw);
    const char* hint = online ? (IsGamepadAvailable(0) ? "STAND ON A PAD TOGETHER TO PLAY     Y  ROOM     START  PAUSE"
                                                       : "STAND ON A PAD TOGETHER TO PLAY     R  ROOM / INVITE     ESC  PAUSE     TAB  MENU")
                              : (IsGamepadAvailable(0) ? "WALK ONTO A PAD TO QUEUE     START  PAUSE     SELECT  MENU"
                                                       : "WALK ONTO A PAD TO QUEUE     ESC  PAUSE     TAB  CASES / INVENTORY / SETTINGS");
    const float hw = (float)MeasureText(hint, 14) + 40;
    DrawRectangleRounded({sw / 2.f - hw / 2, sh - 52.f, hw, 32}, 0.5f, 8, {20, 22, 30, 190});
    TextC(hint, sw / 2.f, sh - 43.f, 14, WHITE);

    // What the pad under me is doing.
    auto bar = [&](const char* title, const char* sub, float fill, Color col) {
        DrawRectangleRounded({sw / 2.f - 170, sh / 2.f + 50, 340, sub ? 80.f : 62.f}, 0.3f, 8, {20, 22, 30, 210});
        TextC(title, sw / 2.f, sh / 2.f + 60, 22, WHITE);
        DrawRectangleRounded({sw / 2.f - 130, sh / 2.f + 92, 260, 8}, 1.f, 6, {60, 64, 80, 255});
        DrawRectangleRounded({sw / 2.f - 130, sh / 2.f + 92, 260 * Clamp(fill, 0.f, 1.f), 8}, 1.f, 6, col);
        if (sub) TextC(sub, sw / 2.f, sh / 2.f + 108, 12, LIGHTGRAY);
    };
    if (online && net.padIndex >= 0) {
        const Pad& pd = pads[net.padIndex];
        bar(TextFormat("STARTING %s", pd.label), "everyone is on the pad", 1.f - net.padT / 3.f, pd.col);
    } else if (game.padIndex >= 0) {
        const Pad& pd = pads[game.padIndex];
        if (!online || pd.perTeam == 0) {
            bar(TextFormat("JOINING %s", pd.label), nullptr, 1.f - game.padT / PAD_TIME, pd.col);
        } else {
            const int H = (int)net.members.size();
            const char* why = H > PadCap(game.padIndex) ? "too many players for this mode"
                            : (!net.bots && H < 2) ? "players-only lobby: needs at least 2 players"
                                                   : "waiting for everyone to stand on this pad";
            bar(TextFormat("%s PAD", pd.label), why, 0.f, pd.col);
        }
    }
    DrawCircle(sw / 2, sh / 2, 3.2f, Fade(BLACK, 0.4f));
    DrawCircle(sw / 2, sh / 2, 2.2f, WHITE);
}
