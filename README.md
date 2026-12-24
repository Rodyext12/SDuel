# Sniper Duels (C++ / raylib)

A fast first-person sniper and knife duel game inspired by Sniper Duels.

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
- **Controls**: keyboard and mouse, plus gamepad (Xbox/PlayStation controllers on PC).
- **Sensitivity Coach**: plays along in the background. Each time you flick your aim onto an enemy, it checks
  whether you turned too far (overshoot) or not far enough (undershoot). After 3 matches it recommends a
  sensitivity under Tab, then Settings, and you can apply it with one click. It keeps refining as you play.
- **Shooting Range (sensitivity test)**: walk onto the **RANGE** pad in the lobby, or click **Open shooting range**
  under Tab, then Settings. 20 targets pop up one at a time at random angles. Flick to each one and shoot.
  Every flick is measured: after each one you see OVERSHOT / UNDERSHOT / SPOT ON. At the end you get your average
  time, accuracy, a chart of all 20 flicks and a recommended sensitivity. **Apply** sets it and starts a new run, so
  you can check the result. Shots in the range have no spread, so only your aim is being measured.
- Progress saves to `sniperduels_save.txt` next to the game.

## Multiplayer
Open **Tab, then Multiplayer**.
- **Host a game**: pick a mode and click **Create Server**, then choose **With bots** or **Players only**.
  Your game runs the match while you play, so nothing else has to stay open. When you close the server or
  quit the game, the match ends for everyone.
- **Join a game**: games on your Wi-Fi show up in the list automatically. For friends somewhere else, the host
  reads out the **internet code** from their room screen (for example `4KQ9Z-T2HX-M7PQ`), and you type it under
  "Join with a code".
- The game asks the host's router to open UDP port 27015 automatically (UPnP). If the room screen says this
  didn't work, the host can forward UDP port 27015 to their PC in the router settings.
- The first time you host, Windows Firewall asks whether to allow Sniper Duels. Click **Allow**.
- **Security**: all match traffic is encrypted and signed (X25519 key exchange plus XChaCha20-Poly1305, using the
  Monocypher library). The join code contains a secret that changes every time a server is created. Without it,
  nobody can join or read the traffic, and addresses that keep trying wrong codes get blocked for a minute.
  The host also checks what players send: no moving during the countdown, no teleporting, no shooting faster than
  the rifle allows. Only share your code with people you want in the game.
- Public matchmaking with strangers needs a small always-online lobby list, and that isn't set up yet.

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
| Pause | Esc | Start |
| Cases, inventory and settings (lobby) | Tab | - |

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
| `net/` | `Multiplayer` (shared), `Host`, `Client`, and `net_transport` (low-level networking and encryption) |

Files include each other relative to `src/`, for example `#include "game/Bots.hpp"`. Anything only used inside one
`.cpp` stays `static` in that file; anything shared is declared in its header.

## Build
You need a C++17 compiler, CMake 3.16 or newer and git. raylib downloads automatically.

```bash
cmake -S . -B build
cmake --build build --config Release
./build/SniperDuels          # Windows: build\Release\SniperDuels.exe
```

- **Windows**: install Visual Studio (with the "Desktop development with C++" workload) and CMake, then run the commands above in a Developer Command Prompt.
- **macOS**: `xcode-select --install` and `brew install cmake`.
- **Linux (Debian/Ubuntu)**: `sudo apt install build-essential cmake git libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`

## Notes and ideas for extending
- Multiplayer is local against bots. Real online play would need a networking layer
  (for example ENet) and a server-authoritative inventory. Without one, trade codes cannot
  stop someone from making up skins.
- raylib can also build for Android and the web (WebAssembly). Console builds need the
  official Xbox/PlayStation developer kits.
- Set bot difficulty (Easy/Normal/Hard) and mouse sensitivity under Tab, then Settings.
