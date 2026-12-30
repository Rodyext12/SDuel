# Bolt & Blade (C++ / raylib)

A fast first-person sniper and knife duel game, inspired by the Roblox game Sniper Duels.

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
- **Two big maps built in Blender**, switching every round. **Dockyard** (44 x 68 m): containers, warehouse walls,
  loading docks, a raised container platform and catwalks along the walls (all reached by ramps), cranes and the sea
  at dusk. **Frost Outpost** (42 x 64 m): snow, quonset huts, fuel tanks, generator sheds with climbable roofs and a
  watchtower in the middle (stand on it or fight under it), with mountains and pines behind the walls. Every spawn
  sits behind a shelter wall that nobody in the other half can see over, so you can't be spawn-killed. Baked
  lighting with soft shadows. Rounds last 75 seconds.
- **Lobby**: a dusk arena with slate walls, gold trim and lit pillars. Glowing duel pads (with lanes on the floor
  leading to them) line the front wall, and the **Armory** in the middle shows your equipped rifle, charm and knife
  turning in a glass case under a spotlight. Online it takes turns showing **everyone's loadout** with their name
  (5 seconds each, or press **E** / X near it for the next player).
- **Settings anywhere**: open them from the pause menu during a match too (Esc or Start, then Settings). Offline the
  match stays paused while you're in there. Mouse sensitivity and the controller deadzone are sliders: drag or click
  them, nudge them with the arrow keys while pointing at them, or highlight one with the controller and push
  left/right (hold the D-pad to sweep). Changes save as soon as you let go.
- **Adaptive bots** (the default): bots get sharper when you win rounds and get kills, and ease off when you struggle.
- **Bots find their way around the maps**: each map gets a navigation grid when it loads (every spot a player can
  stand on, including ramps, platforms, roofs and under the watchtower), and bots plan paths across it. At the start
  of a round each bot picks an opening move (left, middle or right lane, or a high spot like the container platform,
  a catwalk, the tower or a shed roof), then hunts the nearest enemy, replanning as they move.
  During a match they also learn your habits. They watch the spots you get kills from, and if you keep winning knife
  fights they stop rushing you and shoot from range instead. Easy, Normal and Hard are still available under Settings.
- **Presentation**: a teal-vs-coral score bar with round pips, a countdown ring and "GO!", a kill feed in the
  top right, an "ELIMINATED" confirmation, health at the bottom left and ammo at the bottom right, plus a
  ROUND WON / ROUND LOST banner and a panel wipe between rounds. The scope shows a zoomed lens with a chevron
  reticle while the normal view stays dimly visible around it.
- **Weapons up close**: a detailed rifle (with your charm swinging from the scope mount) and blocky arms, and a tanto-style knife.
  The players wear helmets with visors.
- **3D lobby with duel pads**: walk onto a pad and stand on it for 2 seconds to queue.
  Modes: 1v1, 2v2, 3v3, 4v4, 12v12 and Free For All (6 players). Offline, every other player is a bot.
  Online, everyone in your game shares the lobby (see Multiplayer).
- **Aggressive sniping**: one-shot bolt-action sniper with 5 rounds. The scope-in takes only 0.14 s
  so quick-scoping works. Unscoped shots, jump shots and moving shots spread out.
  The sniper un-scopes after every shot.
- **Movement**: slide with C or Left Ctrl while running. Jump out of a slide to keep your speed, and hold
  crouch as you land to chain into another slide (slide-hop). Holding crouch while slow makes you crouch-walk.
- **Knife**: light slash (34 dmg), heavy stab (65 dmg), and an instant-kill backstab. You move 15% faster with the knife out.
- **Rounds**: the first team (or player in FFA) to win 6 rounds takes the match. Each round has a
  3 s freeze, a 1:40 clock, and spectating after you die.
- **Kill cam**: when you're taken out, the game replays the last couple of seconds through the eyes of whoever
  got you (through their scope if they were scoped), slows down for the shot, and shows who it was, the weapon,
  the distance and whether it was a headshot. Hold Q (or A on a controller) to skip it. Online, the replay of your death comes
  from the killer's own game: it sends its recording of the kill (about 30 frames a second, a few KB) to the host,
  who uses it or passes it on to you, so you see exactly what they saw. Everyone sees other players a fraction of
  a second in the past, so your own recording would have you ahead of where they were aiming. **Your own kills** get replayed too:
  when a round ends and you're still standing, the break plays your latest kill of that round from your own
  eyes ("YOUR KILL"), with your skin and charm on the gun.
  The match-winning kill gets its kill cam too: the last round ends like the others (with VICTORY or DEFEAT on
  the banner), and the results screen comes up after. Every copy of the game records the
  last 20 seconds of what it shows. When a round ends on
  a kill, the break before the next round is longer (6.3 s instead of 3.5 s) so the kill cam fits; offline it's
  cut short again once the kill cam ends or you skip it. The killer's gun shows without a skin, since other
  players' skins aren't sent over the network.
- **Skin economy**: +10 coins per kill, +5 per round won, +100 for a match win (+30 for a loss).
  Open Sniper or Knife cases for 150 coins, or the Charm case for 100 (see Charms below). Each skin rolls a rarity (Common 70%, Rare 22%,
  Epic 7%, Legendary 1%), a pattern seed from 0 to 999 that changes how the paint is laid out,
  and a wear value. Wear sets the condition: Mint Condition, Lightly Used, Standard Issue,
  Well-Worn or Battle-Scarred, and adds visible scratches.
  Equipped skins show on your first-person weapon. You can sell skins for coins.
- **Trading**: "Trade away" removes the skin and copies a trade code (like `SD1-5-412-1834-55120`).
  Your friend clicks "Import trade code from clipboard" on their copy of the game.
- **Controls**: keyboard and mouse, plus gamepad (Xbox/PlayStation controllers on PC). For controllers with stick
  drift, drag the **Controller deadzone** slider under Tab, then Settings (0-40%, default 15%). The Settings tab shows both
  sticks live: let go of them, and if a dot sits outside the yellow ring, raise the deadzone until it's inside.
- **Sensitivity Coach**: plays along in the background. Each time you flick your aim onto an enemy, it checks
  whether you turned too far (overshoot) or not far enough (undershoot). After 3 matches it recommends a
  sensitivity under Tab, then Settings, and you can apply it with one click. It keeps refining as you play.
- **Shooting Range (sensitivity test)**: walk onto the **RANGE** pad in the lobby, or click **Open shooting range**
  under Tab, then Settings. 20 targets pop up one at a time at random angles. Flick to each one and shoot.
  Every flick is measured: after each one you see OVERSHOT / UNDERSHOT / SPOT ON. At the end you get your average
  time, accuracy, a chart of all 20 flicks and a recommended sensitivity. **Apply** sets it and starts a new run, so
  you can check the result. Shots in the range have no spread, so only your aim is being measured.
- Progress saves to `boltandblade_save.txt` next to the game (a save from before the rename,
  `sniperduels_save.txt`, is picked up automatically the first time).

## Multiplayer (through Steam)
Online play goes through Steam, so **Steam has to be open and signed in** before you start the game. Without it,
everything else still works; only the Multiplayer tab is switched off.

Open **Tab, then Multiplayer**.
- **Host a game**: pick a mode (it sets how many players fit), choose **Public** (anyone can find it) or **Friends
  only**, click **Create Game**, then **With bots** or **Players only**. You go straight into your lobby. Your game runs
  the match while you play, so nothing else has to stay open. When you close the game or quit, it ends for everyone.
- **Play together in the lobby**: everyone who joins appears in your lobby, walking around with a name tag (with
  the rifle skin they have on underneath), the Armory shows each player's loadout in turn, and the
  panel at the top left lists who's there. **Stand on the same pad together** and, after a 3-second countdown, that
  mode starts for everyone (bots fill the empty slots if the host picked bots; the pad says if there are too many
  players for its mode). After the match everyone is back in the lobby together. The Range pad is just for you.
- **Room panel**: press **R** (Y on a controller) in the lobby for invites, starting the room's mode right away (host),
  or leaving.
- **Invite friends**: in the room panel, click **Invite from Steam** to open the Steam overlay and pick friends. Friends
  can also right-click you in their Steam friends list and choose **Join Game** while Bolt & Blade is open.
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
| Room panel: invites, start, leave (online lobby) | R | Y |
| Armory: next player's loadout (online lobby, near it) | E | X |
| Menus: move / press / back / switch tabs | Mouse / click / Esc / click a tab | D-pad or left stick / A / B / LB, RB |

## Project layout
New to the code? Read **[CODE_GUIDE.md](CODE_GUIDE.md)**: how one frame runs, how a match and online play work,
and step-by-step recipes for adding a skin, charm, map, menu page, setting or network message.

Each topic has its own folder under `src/`, with a `.hpp` (what other files can use) and a `.cpp` (how it works).

| Folder | What's in it |
|---|---|
| `main.cpp` | The window and the main game loop |
| `core/` | `types.hpp` (shared includes) and `Utils` (small math/color helpers) |
| `skins/` | Skin and charm catalogs, loading the Blender-made skin images (wear, pattern variants), case rolls, trade codes |
| `save/` | `Profile`: the save file and settings |
| `world/` | Blender map loader (`Maps.cpp`), bot navigation grid and paths (`Nav.cpp`), map textures, themes, arena and lobby layouts |
| `game/` | `Fighter` (movement), `Game` (match state), `Combat`, `Bots`, `PlayerInput`, `Coach` (sensitivity coach), `Rounds`, `KillCam` |
| `render/` | `Scene`, `Characters` (player models), `ViewModel` (first-person gun and knife), `WeaponModels` (loads and draws the Blender rifle and knife) |
| `ui/` | `Widgets` (buttons, text boxes), `Menus` (Tab menu), `Hud`, `MultiplayerMenu` |
| `range/` | The shooting range sensitivity test |
| `lobby/` | The lobby: duel pads, the Armory, other players and the room panel when online |
| `net/` | `Multiplayer` (shared), `Host`, `Client`, and `net_transport` (Steam lobbies and Steam networking, using Steam's plain C API so any compiler works) |

Files include each other by their path relative to the file doing the including, so you can always see where a header
lives: in `src/game/Rounds.cpp`, `#include "Bots.hpp"` is in the same folder and `#include "../net/Client.hpp"` is in
`src/net/`. Anything only used inside one `.cpp` stays `static` in that file; anything shared is declared in its header.

## Weapon models (Blender)
The sniper rifle and knife are low-poly models made in Blender:

| File | What it is |
|---|---|
| `assets/blender/weapons.blend` | The models, to open and edit in Blender (one collection per part) |
| `assets/models/*.glb` | What the game loads (copied next to the .exe on every build) |
| `tools/blender/make_weapons.py` | The script that builds them from scratch: `blender -b --python tools/blender/make_weapons.py` |

- The rifle is split into parts the game moves or colours separately: `sniper_body` (painted by the skin),
  `sniper_frame` (metal parts), `sniper_scope`, `sniper_bolt` and `sniper_mag` (animated, painted by the skin).
  The knife is `knife_blade` (painted by the skin) and `knife_parts`.
- Materials named **Paint** show the equipped skin. Their UVs run along the weapon (u from the front of the forend to the
  butt; for the knife, from the guard to the tip) and from its top to its bottom, the same layout the skin images use.
- The models are lit by a **Shade** colour attribute (brighter on top, darker underneath), the same light the rest of
  the game's blocky art uses.
- **Editing in Blender**: change a part, then File > Export > glTF 2.0 (.glb) with "Selected Objects", "+Y Up", "Apply
  Modifiers", "UVs", "Normals" and "Vertex Colors", saving over the file with the same name in `assets/models`. Keep the
  sizes: the game animates the parts in the same spots (the rifle points down -Y in Blender, the knife blade too).
- If the files are missing, the game falls back to the older weapons drawn from boxes, so it still runs.
- `tools/blender/check_clipping.py` checks the models for parts poking through each other or lying on top of each other
  (which flickers): `blender -b --python tools/blender/check_clipping.py`.

## Charms (Blender)
Charms are little models that hang from your rifle on a chain. They come from the **Charm Case** (100 coins, same
odds as the weapon cases) and are separate from skins: any charm can go on any sniper skin, or on the default rifle.

| File | What it is |
|---|---|
| `tools/blender/make_charms.py` | Builds all of them: `blender -b --python tools/blender/make_charms.py` |
| `assets/blender/charms.blend` | Every charm, one collection each, to open and tweak in Blender |
| `assets/charms/<name>.glb` | What the game loads (copied next to the .exe on every build) |

- The charms: Dog Tag, Brass Round and Lucky Die (Common); Rubber Duck, Mini Grenade and Skull (Rare); Ruby Heart
  and Frost Crystal (Epic, they glow); Royal Crown and Phoenix Orb (Legendary, glowing gems and a glowing core).
- **Putting one on**: Inventory > Snipers, pick a rifle, click **Add a charm** (or **Charm: ...** to swap it), and
  choose. Or Inventory > Charms, pick a charm, click **Put on** to hang it on the rifle you have equipped. Each rifle
  carries one charm and each charm hangs on one rifle; putting it on another rifle moves it.
- Selling or trading a skin keeps its charm (it goes back to your charms). Selling a charm takes it off its rifle.
- The inventory has three tabs: **Snipers**, **Knives** and **Charms**. The Snipers and Knives tabs start with the
  default weapon, so you can go back to it or put a charm on the default rifle.
- Parts that glow have alpha 0.5 in the models' "Shade" colour; a small shader in `render/WeaponModels.cpp` draws them
  at full brightness with a slow pulse. **Adding a charm**: write a function in `make_charms.py`, add it to
  `CHARMS` there, run the script, then add a line to `CHARMS` in `src/skins/Skins.hpp` with the same file name.

## Skins (Blender)
Every skin is painted in Blender as a node material (noise, Voronoi, wave and gradient textures through colour ramps)
and baked to an image the game puts on the weapon:

| File | What it is |
|---|---|
| `tools/blender/make_skins.py` | Builds and bakes all of them: `blender -b --python tools/blender/make_skins.py` |
| `assets/blender/skins.blend` | The node setups, one material per skin, to open and tweak in Blender |
| `assets/skins/<name>.png` | What the game loads (copied next to the .exe on every build); `wear.png` is the scratch mask |

- **Rarity sets how fancy a skin is.** Common: clean, detailed patterns (camo, hazard stripes, rust, digital). Rare:
  layered designs with a glossy sheen. Epic: glowing accents. Legendary: more glow plus a band of light that sweeps
  along the weapon.
- The image's **alpha channel is the glow mask** (255 = plain paint, 128 = full glow). A small shader in
  `render/WeaponModels.cpp` draws glowing paint at full brightness with a slow pulse, and adds the Legendary shimmer.
- **Wear** comes from `wear.png`: the more worn the skin, the more scratches and chips show bare metal. Odd pattern
  numbers are mirrored along the weapon.
- **Adding a skin**: write a painter function in `make_skins.py`, add it to `SKINS`, run the script, then add a line to
  `CATALOG` in `src/skins/Skins.hpp` with the same file name.
- The inventory, case reveal and HUD show the real 3D weapon with its skin.

## Maps (Blender)
Each match map is modelled in Blender by a script and its lighting is baked into a lightmap:

| File | What it is |
|---|---|
| `tools/blender/make_maps.py` | Builds and bakes the maps: `blender -b --python tools/blender/make_maps.py` (all), or add `-- dockyard` / `-- frost` for one (about 4-6 minutes each) |
| `assets/blender/<map>.blend` | The finished scene, to open and tweak in Blender |
| `assets/maps/<map>.glb` | The playable area, with lightmap UVs |
| `assets/maps/<map>_light.png` | Its baked lighting (sun, sky and bounce light, colours included) |
| `assets/maps/<map>_backdrop.glb` | Scenery outside the walls (sea, cranes, mountains), simply shaded |
| `assets/maps/<map>.txt` | Name, size, sky colours, spawn points and the collision boxes |

- The game loads everything in `assets/maps` at start (copied next to the .exe on every build) and plays the maps in
  turn, one per round. If the folder is missing it falls back to the old built-in test arena.
- Collision is a list of boxes and ramps written by the script next to each piece it places, so what you see is what
  you bump into. Ramps are real slopes in the game: you walk up and down them smoothly, their sides are solid and they
  stop bullets. Ledges up to 0.5 m high can be walked onto without jumping.
- **Spawn shelters**: each team spawns behind a wall (containers on Dockyard, blast walls on Frost) with short wings
  at both ends. `tools/blender/check_spawns.py` proves nobody can be spawn-killed: it stands a player on every spot
  they can reach in the rest of the map (on the ground, on ramps, and on anything they can climb or jump onto) and
  checks they can't see any spawn point. Run `python3 tools/blender/check_spawns.py assets/maps/*.txt` after changing
  a map; it also flags spawn points that are inside something.
- **No texture clipping**: `MAPS_CHECK=1 blender -b --python tools/blender/make_maps.py` lists surfaces of different
  pieces that sit in the same plane facing the same way (they would flicker, "z-fighting") and pieces poking
  through each other, ignoring faces nobody can see. Painted lines and trodden paths float 1.2-1.6 cm above the
  ground, and the game draws the world with an 8 cm near clip (raylib's default is 1 cm), which makes the depth
  buffer precise enough that nothing that close flickers even far away.
- `MAPS_TXT_ONLY=1 blender -b --python tools/blender/make_maps.py` writes just the layout (collision, ramps, spawns)
  in a few seconds, without the bake, for quick checks.
- Maps are mirror images for the two teams (`sym()` in the script places a piece and its mirrored copy), so neither
  side has an advantage.
- **Adding a map**: write a `build_<key>()` function using the pieces in `make_maps.py` (containers, crates, barriers,
  ramps, huts, tanks, lamps), add it to `MAPS`, run the script, then add the key to `MAP_KEYS` in
  `src/world/Maps.cpp`.
- Blender 4.x works. The bake uses Cycles on the CPU with denoising off.

## Build
You need a C++17 compiler, CMake 3.18 or newer, git, and the **Steamworks SDK** in place (see
"Before you build" at the top). raylib downloads automatically.

```bash
cmake -S . -B build
cmake --build build --config Release
./build/BoltAndBlade         # Windows: build\Release\BoltAndBlade.exe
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
  `build-win/` then holds `BoltAndBlade.exe`, `steam_api64.dll` and `steam_appid.txt`. Copy all three to the Windows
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
