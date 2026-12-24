# Sniper Duels (C++ / raylib)

A fast first-person sniper and knife duel game inspired by Sniper Duels.

## Before you build: get the Steamworks SDK
Online play uses Steam, so the game needs Valve's **Steamworks SDK** to build. It is **not included in this repo**:
Valve's license only lets the SDK's `redistributable_bin` files be shared, so everyone who builds the game downloads
their own copy. It's free.

1. Go to **https://partner.steamgames.com**, sign in with your normal Steam account, and accept the
   **Steamworks SDK Access Agreement** (no payment needed).
2. Download the latest **Steamworks SDK** zip (named like `steamworks_sdk_165.zip`).
3. Put it in the game folder, in one of these two ways:
   - **Easiest**: drop the zip itself into the game folder (next to `CMakeLists.txt`) or the folder just above it.
     CMake unzips it into `steamworks_sdk/` the first time you build.
   - **Or unzip it yourself** into a folder called `steamworks_sdk` inside the game folder. When it's right,
     this file exists:
     ```
     <game folder>/steamworks_sdk/sdk/public/steam/steam_api.h
     ```

Where the files end up:
```
SDuel/                         <- the game folder (this repo)
├── CMakeLists.txt
├── src/
└── steamworks_sdk/            <- you add this (it's in .gitignore, so it never gets uploaded)
    └── sdk/
        ├── public/steam/      <- headers the game compiles against
        └── redistributable_bin/   <- steam_api64.dll (Windows) and linux64/libsteam_api.so (Linux)
```

Moving an unzipped SDK into place:
- **Windows**: in File Explorer, move the unzipped `steamworks_sdk_165` folder into the game folder and rename it to
  `steamworks_sdk`.
- **Linux**: `mv ~/Downloads/steamworks_sdk_165 ~/path/to/SDuel/steamworks_sdk`

If CMake says **"Steamworks SDK not found"**, the SDK isn't in one of those places (check the path above). Players who
only want to play don't need the SDK: a ready-built copy of the game (the program plus `steam_api64.dll` or
`libsteam_api.so`, plus `steam_appid.txt`) is enough.

## Features
- **Two map themes** on a compact 30 x 44 m arena, switching every round. **Sunset Yard** has sandstone panels, teal
  shipping crates, amber hazard stripes and a dusk sky. **Frost Port** has steel-blue panels, rust crates, red-white
  stripes and a winter sky. Rounds last 75 seconds.
- **Clean lobby**: a row of six duel pads, each with a sign, in a bright white-and-mint hall.
- **Adaptive bots** (the default): bots get sharper when you win rounds and get kills, and ease off when you struggle.
  During a match they also learn your habits. They watch the spots you get kills from, and if you keep winning knife
  fights they stop rushing you and shoot from range instead. Easy, Normal and Hard are still available under Settings.
- **Presentation**: a teal-vs-coral score bar with round pips, a countdown ring and "GO!", a kill feed in the
  top right, an "ELIMINATED" confirmation, health at the bottom left and ammo at the bottom right, plus a
  ROUND WON / ROUND LOST banner and a panel wipe between rounds. The scope shows a zoomed lens with a chevron
  reticle while the normal view stays dimly visible around it.
- **Weapons up close**: a detailed rifle with a swinging dog-tag charm and blocky arms, and a tanto-style knife.
  The players wear helmets with visors.
- **3D lobby with duel pads**: walk onto a pad and stand on it for 2 seconds to queue.
  Modes: 1v1, 2v2, 3v3, 4v4, 12v12 and Free For All (6 players). Every other player is a bot.
- **Aggressive sniping**: one-shot bolt-action sniper with 5 rounds. The scope-in takes only 0.14 s
  so quick-scoping works. Unscoped shots, jump shots and moving shots spread out.
  The sniper un-scopes after every shot.
- **Movement**: slide with C or Left Ctrl while running. Jump out of a slide to keep your speed, and hold
  crouch as you land to chain into another slide (slide-hop). Holding crouch while slow makes you crouch-walk.
- **Knife**: light slash (34 dmg), heavy stab (65 dmg), and an instant-kill backstab. You move 15% faster with the knife out.
- **Rounds**: the first team (or player in FFA) to win 6 rounds takes the match. Each round has a
  3 s freeze, a 1:40 clock, and spectating after you die.
- **Skin economy**: +10 coins per kill, +5 per round won, +100 for a match win (+30 for a loss).
  Open Sniper or Knife cases for 150 coins. Each skin rolls a rarity (Common 70%, Rare 22%,
  Epic 7%, Legendary 1%), a pattern seed from 0 to 999 that changes how the paint is laid out,
  and a wear value. Wear sets the condition: Mint Condition, Lightly Used, Standard Issue,
  Well-Worn or Battle-Scarred, and adds visible scratches.
  Equipped skins show on your first-person weapon. You can sell skins for coins.
- **Trading**: "Trade away" removes the skin and copies a trade code (like `SD1-5-412-1834-55120`).
  Your friend clicks "Import trade code from clipboard" on their copy of the game.
- **Controls**: keyboard and mouse, plus gamepad (Xbox/PlayStation controllers on PC). For controllers with stick
  drift, set the **Controller deadzone** under Tab, then Settings (0-40%, default 15%). The Settings tab shows both
  sticks live: let go of them, and if a dot sits outside the yellow ring, raise the deadzone until it's inside.
- **Sensitivity Coach**: plays along in the background. Each time you flick your aim onto an enemy, it checks
  whether you turned too far (overshoot) or not far enough (undershoot). After 3 matches it recommends a
  sensitivity under Tab, then Settings, and you can apply it with one click. It keeps refining as you play.
- **Shooting Range (sensitivity test)**: walk onto the **RANGE** pad in the lobby, or click **Open shooting range**
  under Tab, then Settings. 20 targets pop up one at a time at random angles. Flick to each one and shoot.
  Every flick is measured: after each one you see OVERSHOT / UNDERSHOT / SPOT ON. At the end you get your average
  time, accuracy, a chart of all 20 flicks and a recommended sensitivity. **Apply** sets it and starts a new run, so
  you can check the result. Shots in the range have no spread, so only your aim is being measured.
- Progress saves to `sniperduels_save.txt` next to the game.

## Multiplayer (through Steam)
Online play goes through Steam, so **Steam has to be open and signed in** before you start the game. Without it,
everything else still works; only the Multiplayer tab is switched off.

Open **Tab, then Multiplayer**.
- **Host a game**: pick a mode, choose **Public** (anyone can find it) or **Friends only**, click **Create Game**,
  then **With bots** or **Players only**. Your game runs the match while you play, so nothing else has to stay open.
  When you close the game or quit, the match ends for everyone.
- **Invite friends**: in your room, click **Invite from Steam** to open the Steam overlay and pick friends. Friends can
  also right-click you in their Steam friends list and choose **Join Game** while Sniper Duels is open.
- **Join a game**: the **Open games** list shows your friends' games first (marked FRIEND), then public games
  from anyone. It refreshes every few seconds.
- No router setup: when two players can't connect directly, Steam sends the traffic through its relay servers.
- **Smooth movement**: other players are drawn 0.1 s in the past, blended between the positions they sent, so they move
  smoothly even when packets arrive unevenly or a few get lost.
- **Pausing online**: Esc (or the Steam overlay, Shift+Tab) opens the pause menu, but the match keeps going for
  everyone else. Only your own controls stop.
- **Security**: Steam encrypts every packet, and every player is a signed-in Steam account. The host only accepts
  packets from players in its Steam lobby. The host also checks what players send: no moving during the countdown,
  no teleporting, no shooting faster than the rifle allows.
- **Same version only**: every copy knows its game version (`GAME_VERSION` in `src/core/Version.hpp`) and the Git
  commit it was built from (filled in automatically on every build). The games list marks games on a different version
  and won't let you join them, and the host turns away anyone whose version doesn't match, saying who has which. Your
  version is shown in the Multiplayer and Settings tabs. If you and a friend can't join each other, both pull the latest
  code and rebuild. A copy built without Git (from a zip) only compares `GAME_VERSION`.
- **App ID 480**: while the game isn't on the Steam store it uses Valve's public test app, "Spacewar". That's why
  Steam shows you as playing Spacewar. `steam_appid.txt` next to the .exe holds the number. If you ever put the game
  on Steam, set your own App ID with `-DSTEAM_APP_ID=...` (or edit the default in `CMakeLists.txt`).

## Controls
| Action | Keyboard / Mouse | Gamepad |
|---|---|---|
| Move / Jump | WASD / Space | Left stick / A |
| Slide (while moving) / Crouch (hold) | C or Left Ctrl | B |
| Look | Mouse | Right stick |
| Fire / Slash | Left click | RT |
| Scope / Heavy stab | Right click | LT |
| Sniper / Knife | 1 / 2, Q or mouse wheel to swap | Y |
| Reload | R | X |
| Inspect weapon | F | - |
| Pause (lobby or match; has Quit Game in the lobby) | Esc | Start |
| Cases, inventory and settings (lobby) | Tab | Select (Back/View) |
| Menus: move / press / back / switch tabs | Mouse / click / Esc / click a tab | D-pad or left stick / A / B / LB, RB |

## Project layout
Each topic has its own folder under `src/`, with a `.hpp` (what other files can use) and a `.cpp` (how it works).

| Folder | What's in it |
|---|---|
| `main.cpp` | The window and the main game loop |
| `core/` | `types.hpp` (shared includes) and `Utils` (small math/color helpers) |
| `skins/` | Skin catalog, patterns and wear, case rolls, trade codes |
| `save/` | `Profile`: the save file and settings |
| `world/` | Map textures, themes, arena and lobby layouts |
| `game/` | `Fighter` (movement), `Game` (match state), `Combat`, `Bots`, `PlayerInput`, `Coach` (sensitivity coach), `Rounds` |
| `render/` | `Scene`, `Characters` (player models), `ViewModel` (first-person gun and knife) |
| `ui/` | `Widgets` (buttons, text boxes), `Menus` (Tab menu), `Hud`, `MultiplayerMenu` |
| `range/` | The shooting range sensitivity test |
| `lobby/` | The lobby and duel pads |
| `net/` | `Multiplayer` (shared), `Host`, `Client`, and `net_transport` (Steam lobbies and Steam networking, using Steam's plain C API so any compiler works) |

Files include each other by their path relative to the file doing the including, so you can always see where a header
lives: in `src/game/Rounds.cpp`, `#include "Bots.hpp"` is in the same folder and `#include "../net/Client.hpp"` is in
`src/net/`. Anything only used inside one `.cpp` stays `static` in that file; anything shared is declared in its header.

## Build
You need a C++17 compiler, CMake 3.18 or newer, git, and the **Steamworks SDK** in place (see
"Before you build" at the top). raylib downloads automatically.

```bash
cmake -S . -B build
cmake --build build --config Release
./build/SniperDuels          # Windows: build\Release\SniperDuels.exe
```

The build copies `steam_api64.dll` (`libsteam_api.so` on Linux) and `steam_appid.txt` next to the game. Keep them
together if you share the game with friends.

- **Windows**: install Visual Studio (with the "Desktop development with C++" workload), open this folder, press Run.
- **Windows build from Linux** (MinGW-w64): install the cross compiler (`sudo apt install g++-mingw-w64-x86-64`, or
  `sudo pacman -S mingw-w64-gcc` on Arch), then:
  ```bash
  cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
  cmake --build build-win -j4
  ```
  `build-win/` then holds `SniperDuels.exe`, `steam_api64.dll` and `steam_appid.txt`. Copy all three to the Windows
  PC. MinGW's runtime is built into the .exe, so nothing else needs installing there.
- **macOS**: `xcode-select --install` and `brew install cmake`.
- **Linux (Debian/Ubuntu)**: `sudo apt install build-essential cmake git libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`

The `steamworks_sdk/` folder is in `.gitignore`: Valve only allows sharing the files in `redistributable_bin`, so
don't upload the SDK itself.

## Notes and ideas for extending
- Skins live in each player's save file, so trade codes can't stop someone from making up skins. Steam Inventory
  could fix that if the game ever gets its own App ID.
- raylib can also build for Android and the web (WebAssembly). Console builds need the
  official Xbox/PlayStation developer kits.
- Set bot difficulty (Easy/Normal/Hard) and mouse sensitivity under Tab, then Settings.
