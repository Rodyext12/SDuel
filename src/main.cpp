// Bolt & Blade - a small arena shooter about quick-scoping and knife fights, built on raylib.
//
// This file opens the window and runs the main loop; everything else lives in the folders next to it
// (see "Project layout" in README.md). Online play goes through Steam, in net/net_transport.cpp.

#include "core/types.hpp"
#include "core/Utils.hpp"
#include "game/Fighter.hpp"
#include "game/Game.hpp"
#include "game/KillCam.hpp"
#include "game/Rounds.hpp"
#include "lobby/Lobby.hpp"
#include "net/Multiplayer.hpp"
#include "net/net_transport.hpp"
#include "range/Range.hpp"
#include "render/Scene.hpp"
#include "render/ViewModel.hpp"
#include "render/WeaponModels.hpp"
#include "save/Profile.hpp"
#include "skins/Skins.hpp"
#include "ui/Hud.hpp"
#include "ui/Menus.hpp"
#include "ui/MultiplayerMenu.hpp"
#include "ui/Widgets.hpp"
#include "world/Maps.hpp"
#include "world/World.hpp"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <string>

// mira: if you're reading this you're either fixing something or about to break something. pick one.
// --- Steam overlay ---
// The Steam overlay (Shift+Tab, or the invite window) needs the mouse. While it's open the game lets go of
// the cursor and ignores input; in a match it also opens the pause menu, so you come back to that.
static void HandleSteamOverlay() {
    static bool hadCursorLocked = false;
    const bool open = transport::OverlayActive();
    if (open == game.inputBlocked) return;
    game.inputBlocked = open;
    if (open) {
        hadCursorLocked = IsCursorHidden();
        if (game.screen == SCR_MATCH && game.menu == MENU_NONE && game.phase != PH_MATCH_END) game.menu = MENU_PAUSE;
        EnableCursor();
    } else if (hadCursorLocked && game.menu == MENU_NONE && game.screen != SCR_MATCH && !(game.screen == SCR_RANGE && RangeFinished())) {
        DisableCursor();  // back to walking around the lobby or the range
    }
}

// --- Command-line options (Antoine) ---
// Start the game with options like:  BoltAndBlade.exe --fullscreen --width=1920 --height=1080
// Each --name or --name=value lands in game.flags; game.isFlag("name") says whether it was given.
//
// Working now:
//   --fullscreen
//   --width=
//   --height=
//   --maxfps=
// Ideas to add (! = only in test builds, not in the release version):
//   General: --noSteam
//            --offline         like --noSteam, but also turns off the rest of multiplayer
//            --noTexture
//          ! --wireFrame
//          ! --setCash=
//          ! --freeRole        test opening cases
//   Game:    --map=            load you into any map with no clock, to preview and test it
//            --showShot=       show shots for this many seconds, as the host and the clients saw them,
//                              like CS:GO's sv_showimpacts
//          ! --setTimeScale=
// mira: antoine wrote this part. it works. I checked. twice.
static int ParsingFlags(const int& ac, const char* const* av) {
    if (ac == 1) { return 0; }
    for (int i = 1; i < ac; i++) {
        const size_t len = std::strlen(av[i]);
        if (len > 2 && std::strncmp(av[i], "--", 2) == 0) {
            size_t j = 2;
            while (j < len && av[i][j] != '=') { j++; }
            std::string key;
            key.assign(av[i] + 2, j - 2);
            if (av[i][j] == '=') {
                game.flags[key] = av[i] + j + 1;
            } else {
                game.flags[key] = "";
            }
        }
    }
#ifdef PRINT_FLAGS   // build with PRINT_FLAGS defined to list the options at startup
    std::map<std::string, std::string>::iterator it = game.flags.begin();
    for (; it != game.flags.end(); it++) {
        std::cout << it->first << ":" << it->second << std::endl;
    }
#endif
    return 0;
}

static void setStartWindowSize(int& width, int& height) {
    if (game.isFlag("width")) {
        int temp = std::atoi(game.flags["width"].c_str());
        if (temp != 0) { width = temp; }
    }
    if (game.isFlag("height")) {
        int temp = std::atoi(game.flags["height"].c_str());
        if (temp != 0) { height = temp; }
    }
}

// --- Startup and the main loop ---
// juno: the whole game happens in this loop. no pressure.
int main(int ac, char** av) {   // the standard form, which every compiler accepts
    if (ParsingFlags(ac, av)) {
        return 1;
    }
    transport::Init();  // before the window, so the Steam overlay can attach to it
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    int width = 1280;
    int height = 720;
    setStartWindowSize(width, height);
    InitWindow(width, height, "Bolt & Blade");   // open at the asked-for size (it used to open at 900x900 and jump)
    SetExitKey(KEY_NULL);
    SetRandomSeed(time(nullptr));
    int fps = 144;
    if (game.isFlag("maxfps")) {
        int temp = std::atoi(game.flags["maxfps"].c_str());
        if (temp != 0 && temp > 0) { fps = temp; }
    }
    SetTargetFPS(fps);
    SetWindowSize(width, height);
    if (game.isFlag("fullscreen")) {
        ToggleFullscreen();
    }
    game.audio.Init();
    game.audio.AddAudio("assets/audio/sound/pew.mp3");
    LoadProfile();
    LoadSkinImages();  // skins painted in Blender (assets/skins)
    LoadWeaponModels();  // the Blender-made rifle and knife; the old drawn ones are used if the files are missing
    LoadMaps();          // match maps made in Blender (assets/maps)
    // Near clip at 8 cm (raylib's default is 1 cm): the depth buffer gets about 8x more precise, so surfaces
    // close together far away don't flicker. Only the first-person gun uses a closer one (render/ViewModel.cpp).
    rlSetClipPlanes(WORLD_NEAR, WORLD_FAR);
    GoToLobby();
    game.audio.ImportMusic("assets/audio/music");
    //game.audio.PlayAudio("Backrooms - Still Life (Saxrooms Cover) - Nick Zoulek.mp3", 0.05, 0, e_music);
    game.audio.PlayAudio("pew.mp3", 1);
    while (!WindowShouldClose() && !game.quit) {
        game.audio.StartMusic();
        game.audio.Update();
        const float dt = std::min(GetFrameTime(), 0.05f);
        const int sw = GetScreenWidth(), sh = GetScreenHeight();
        UiBeginFrame();  // controller navigation for menus
        NetUpdate(dt);
        HandleSteamOverlay();
        if (game.screen == SCR_LOBBY) UpdateLobby(dt);
        else if (game.screen == SCR_RANGE) UpdateRange(dt);
        else UpdateMatch(dt);
        if (game.screen == SCR_MATCH) KillCamTick(dt);   // records the match, and plays the kill cam

        // Camera: first person, death cam, kill cam, or spectating
        const bool firstPerson = game.screen == SCR_LOBBY || game.f[0].alive;
        // The kill cam (your death, or your own kill at the end of a round) swaps the recorded players in
        // while the scene is drawn, and back before the HUD.
        const bool killCam = game.screen == SCR_MATCH && KillCamActive();
        if (killCam) KillCamApply();
        Camera3D cam{};
        cam.up = {0, 1, 0};
        cam.projection = CAMERA_PERSPECTIVE;
        cam.fovy = 75.f;
        if (killCam) {
            cam = KillCamCamera(75.f);   // through the eyes of whoever got the kill
        } else if (firstPerson) {
            const Fighter& me = game.f[0];
            const Vector3 fwd = Forward(me.yaw, me.pitch + (game.screen != SCR_LOBBY ? view.punch : 0.f));
            cam.position = EyePos(me);
            cam.target = Vector3Add(cam.position, fwd);
            if (game.screen != SCR_LOBBY) {
                cam.up = Vector3RotateByAxisAngle({0, 1, 0}, fwd, view.camRoll);
                cam.fovy = view.fov;
            } else {
                cam.fovy = 78.f;
            }
        } else if (game.deathCamT > 0 && game.killerId >= 0) {
            // Death cam: pull back from your body and turn toward whoever got you.
            const Fighter& me = game.f[0];
            const Fighter& k = game.f[game.killerId];
            Vector3 toK = Vector3Subtract(k.pos, me.pos);
            toK.y = 0;
            toK = Vector3Length(toK) > 0.01f ? Vector3Normalize(toK) : FlatForward(me.yaw);
            const float t = 1.f - game.deathCamT / DEATH_CAM_TIME;
            cam.position = Vector3Add(me.pos, Vector3Add(Vector3Scale(toK, -2.5f - t), {0, 2.2f + t, 0}));
            cam.target = Vector3Lerp(Vector3Add(me.pos, {0, 0.5f, 0}), EyePos(k), Smooth(t * 1.5f));
        } else {
            if (game.spectate < 0 || !game.f[game.spectate].alive) {
                game.spectate = -1;
                for (size_t i = 0; i < game.f.size(); i++)
                    if (game.f[i].alive && (game.ffa || game.f[i].team == game.f[0].team)) { game.spectate = (int)i; break; }
                if (game.spectate < 0)
                    for (size_t i = 0; i < game.f.size(); i++) if (game.f[i].alive) { game.spectate = (int)i; break; }
            }
            if (game.spectate >= 0) {
                const Fighter& v = game.f[game.spectate];
                cam.position = Vector3Add(EyePos(v), Vector3Add(Vector3Scale(FlatForward(v.yaw), -3.f), {0, 0.8f, 0}));
                cam.target = Vector3Add(EyePos(v), Vector3Scale(Forward(v.yaw, v.pitch), 10.f));
            } else {
                cam.position = {0, 20, -30};
                cam.target = {0, 0, 0};
            }
        }
        float scopeA = 0.f;
        if (killCam) scopeA = KillCamScope();   // the scope of whoever got the kill
        else if (firstPerson && game.screen != SCR_LOBBY && game.f[0].weapon == W_SNIPER) scopeA = Smooth((game.f[0].scopeT - 0.55f) / 0.35f);
        if (scopeA > 0.f) {
            if (scopeRT.id == 0 || scopeRT.texture.width != sw || scopeRT.texture.height != sh) {
                if (scopeRT.id) UnloadRenderTexture(scopeRT);
                scopeRT = LoadRenderTexture(sw, sh);
            }
            Camera3D zc = cam;
            zc.fovy = 78.f / 3.6f;
            BeginTextureMode(scopeRT);
            ClearBackground(skyBottom);
            DrawRectangleGradientV(0, 0, sw, sh, skyTop, skyBottom);
            DrawScene(zc, killCam ? KillCamKiller() : 0);
            EndTextureMode();
        }

        BeginDrawing();
        ClearBackground(skyBottom);
        DrawRectangleGradientV(0, 0, sw, sh, skyTop, skyBottom);
        if (game.screen == SCR_LOBBY) {
            DrawLobby3D(cam);
            DrawLobbyHUD(cam, sw, sh);
            if (game.menu == MENU_ROOM) {
                MenuRoom(sw, sh);
            } else if (game.menu == MENU_PAUSE) {
                MenuLobbyPause(sw, sh);
            } else if (game.menu != MENU_NONE) {
                DrawHubTabs(sw);
                if (game.menu == MENU_HUB_CASES) MenuCases(sw, sh);
                else if (game.menu == MENU_HUB_INV) MenuInventory(sw, sh);
                else if (game.menu == MENU_HUB_SETTINGS) MenuSettings(sw);
                else if (game.menu == MENU_HUB_MP) MenuMultiplayer(sw, sh);
            }
        } else {
            DrawScene(cam, killCam ? KillCamKiller() : firstPerson ? 0 : -1);
            // Name tags over your teammates
            for (size_t i = 1; i < game.f.size(); i++) {
                const Fighter& o = game.f[i];
                if (!o.alive || game.ffa || o.team != game.f[0].team) continue;
                const Vector3 hp = {o.pos.x, o.pos.y + 2.1f, o.pos.z};
                if (Vector3DotProduct(Vector3Subtract(hp, cam.position), Vector3Subtract(cam.target, cam.position)) <= 0) continue;
                const Vector2 s = GetWorldToScreen(hp, cam);
                TextC(o.name.c_str(), s.x, s.y, 14, Shade(TeamColor(o.team), 1.35f));
            }
            if (killCam) {   // the killer's gun: yours with your skin, or someone else's without (skins aren't sent online)
                const Fighter& k = KillCamKillerState();
                if (k.weapon != W_SNIPER || k.scopeT < 0.85f) DrawViewModel(k, KillCamYours());
                if (scopeA > 0.f) DrawScopeOverlay(sw, sh, scopeA);
            } else if (firstPerson) {
                if (game.f[0].weapon != W_SNIPER || game.f[0].scopeT < 0.85f) DrawViewModel(game.f[0]);
                if (scopeA > 0.f) DrawScopeOverlay(sw, sh, scopeA);
            }
            if (killCam) KillCamRestore();   // live players back before the HUD
            if (game.screen == SCR_RANGE) {
                DrawRangeMarker(cam);
                DrawRangeHUD(sw, sh, scopeA);
            } else {
                DrawMatchHUD(sw, sh, killCam ? 0.f : scopeA);
            }
        }
        if (game.toastT > 0) {
            game.toastT -= GetFrameTime();
            const int tw = MeasureText(game.toast.c_str(), 20);
            DrawRectangle(sw / 2 - tw / 2 - 14, sh - 110, tw + 28, 36, {0, 0, 0, 200});
            DrawText(game.toast.c_str(), sw / 2 - tw / 2, sh - 102, 20, WHITE);
        }
        //! exp:
        const pMusic& mu = game.audio.GetCurrentMusic();
        DrawText(TextFormat("name:%s\n%1.f/%1.f", mu.name, mu.time, mu.total), 90, 90, 20, GREEN);
        //!
        EndDrawing();
    }
    game.audio.Clean();
    SaveProfile();
    NetLeave();
    transport::Shutdown();
    UnloadMaps();
    UnloadWeaponModels();
    UnloadSkinImages();
    CloseWindow();
    return 0;
}
