# Bolt & Blade code guide

This is for anyone opening the code for the first time. It explains how the pieces fit together, so you know
where to look and what to change. For building, controls and the Blender assets, see [README.md](README.md).

Every header (`.hpp`) has a comment on each function and struct, so once you know which file you need, its
header tells you how to use it without reading the `.cpp`.

## Contents
- [The basics](#the-basics)
- [Where things live](#where-things-live)
- [One frame, step by step](#one-frame-step-by-step)
- [The game state](#the-game-state)
- [A match from start to finish](#a-match-from-start-to-finish)
- [Fighters, movement and bots](#fighters-movement-and-bots)
- [Drawing](#drawing)
- [Online play](#online-play)
- [Your save file, skins and charms](#your-save-file-skins-and-charms)
- [How to...](#how-to)
- [Testing and debugging](#testing-and-debugging)

## The basics
- **C++17 and [raylib](https://www.raylib.com/)** (window, input, drawing, models), built with **CMake**. raylib
  is downloaded by CMake on the first build. Online play goes through **Steam** (see `net/net_transport.cpp`).
- **One global holds the game**: `game` (in `game/Game.hpp`). Which screen you're on, every fighter, the score,
  the round, the menus. Most code reads and changes it directly.
- **`game.f[0]` is always you.** Everyone else (bots, other players) comes after. Online, a guest's own fighter is
  swapped into slot 0 so this stays true everywhere (see `MapIdx` in `net/Multiplayer.hpp`).
- **Units**: metres, seconds and radians. **y is up.** In first-person weapon space the gun points down **-z**.
- **Timers count down.** Fields ending in `T` or `Cd` (like `reloadT`, `fireCd`) are seconds left; 0 means done.
- **Each topic is a folder** under `src/` with a `.hpp` (what other files can use) and a `.cpp` (how it works).
  Includes use relative paths (`#include "../net/Client.hpp"`), so you can always see where a header lives.
  Helpers used only inside one `.cpp` are `static` there.
- **Inside each `.cpp`**, the first line says what the file is for, and `// --- Section ---` headers split it
  into parts.
- **Comments signed `mira:`, `kai:` or `juno:`** are the crew's asides. Most are jokes, but some are real
  warnings (like bumping `NET_VERSION`). Read them before changing the code under them.

## Where things live

| Folder | What's in it | Start with |
|---|---|---|
| `main.cpp` | Startup, command-line options, and the main loop | `main()` |
| `core/` | Shared includes, small math/colour helpers, the version check | `types.hpp`, `Utils.hpp` |
| `game/` | The rules: fighters and movement, combat, rounds, bots, your input, the kill cam, the sensitivity coach | `Game.hpp`, `Fighter.hpp` |
| `world/` | Collision (walls, ramps), generated textures, the lobby and test arena, the Blender maps, bot navigation | `World.hpp`, `Maps.hpp` |
| `render/` | Drawing the scene, characters, your first-person gun, and the Blender weapon and charm models | `Scene.hpp`, `ViewModel.hpp` |
| `ui/` | Buttons and other widgets, the Tab menu, the in-match HUD, the Multiplayer tab | `Widgets.hpp` |
| `lobby/` | The lobby you walk around in: duel pads, the armory, other players online | `Lobby.hpp` |
| `range/` | The shooting range sensitivity test | `Range.hpp` |
| `skins/` | The skin and charm catalogs, skin images, case rolls, trade codes | `Skins.hpp` |
| `save/` | Your save file: coins, items, settings | `Profile.hpp` |
| `net/` | Online play: Steam lobbies and messages, hosting, joining, smooth movement | `Multiplayer.hpp` |
| `assets/` | Models, skin images, charm models and maps the game loads | |
| `tools/blender/` | The Python scripts that build every asset in Blender | |

## One frame, step by step
`main()` sets everything up, then loops once per frame until you quit:

1. **Startup (once):** read command-line options, start Steam, open the window, load your save
   (`LoadProfile`), the skin images, the weapon models and the maps, then `GoToLobby()`.
2. **Read the network** (`NetUpdate`): messages from the host or guests, and send ours.
3. **Update the current screen**: `UpdateLobby`, `UpdateRange` or `UpdateMatch`. These run your input, bots,
   combat and the round clock (see [A match](#a-match-from-start-to-finish)).
4. **Kill cam** (`KillCamTick`, matches only): records every player this frame, or plays a replay back.
5. **Pick the camera**: your eyes, the death cam pulling back from your body, the kill cam (the killer's eyes),
   or a teammate to spectate.
6. **Scope**: if a scope is up, the whole scene is drawn a second time, zoomed, into `scopeRT`.
7. **Draw**: the 3D scene (`DrawScene`), then your gun (`DrawViewModel`), then the HUD or the menus on top.

During a kill cam, step 7 swaps the recorded players in (`KillCamApply`), draws them, and swaps the live ones
back (`KillCamRestore`) before the HUD. The live game is untouched.

## The game state
`Game` (in `game/Game.hpp`) holds everything about right now. The fields you'll touch most:

| Field | Meaning |
|---|---|
| `screen` | `SCR_LOBBY`, `SCR_MATCH` or `SCR_RANGE` |
| `menu` | which menu is open (`MENU_NONE` while playing) |
| `f` | every fighter; `f[0]` is you |
| `phase`, `phaseT` | the part of the round (`PH_FREEZE`, `PH_LIVE`, `PH_ROUND_END`, `PH_MATCH_END`) and its time left |
| `round`, `score`, `roundClock` | the round number, rounds won per team, time left in the round |
| `perTeam`, `ffa`, `numTeams` | the mode: 1v1, 2v2... or free-for-all |
| `tracers`, `feed` | bullet trails and the kill feed |

Your save file is the other global: `profile` (in `save/Profile.hpp`).

## A match from start to finish
1. **Start**: offline, stepping on a lobby pad calls `StartMatch(perTeam, ffa)`, which adds bots and calls
   `BeginMatch`. Online, the host builds the fighter list and sends `S_START` (`NetHostStartMatch`).
2. **Each round**: `SpawnRound()` loads that round's map (the Blender maps take turns), puts everyone at a spawn
   point and starts the freeze time (`PH_FREEZE`): you can look but not move.
3. **Live** (`PH_LIVE`): `UpdateMatch` runs every frame: your input (`PlayerLook`, `PlayerMove`,
   `PlayerCombat`), each bot (`UpdateBot`), weapon timers and the round clock.
4. **Hits**: a shot (`FireSniper`) or swing (`KnifeAttack`) that lands calls `Damage`. A kill updates the score,
   the kill feed and the kill cam. Online, a guest only reports the hit (`C_HIT`); the host decides.
5. **Round end** (`PH_ROUND_END`): a team is wiped out or time runs out. The break is longer when it ended on a
   kill, so the kill cam has time to play.
6. **Match end**: the first team to `TEAM_TARGET_SCORE` rounds wins. The match ends *after* the last kill cam
   (`FinishMatch` in `game/Rounds.cpp`): coins are paid out and everyone goes back to the lobby.

## Fighters, movement and bots
- **`Fighter`** (`game/Fighter.hpp`) is one player: position, look direction, health, weapon state, animation
  state, and some fields only bots use.
- **`MoveFighter`** moves anyone for one frame: walking, jumping, crouching, sliding, gravity, and collision with
  `walls` and `ramps` (`world/World.hpp`). You, bots and the range all use it.
- **Your input** (`game/PlayerInput.cpp`) turns the mouse, keyboard and controller into a direction to walk,
  jump and crouch, and weapon actions. Controller sticks get the deadzone from Settings (`PadStick`).
- **Bots** (`game/Bots.cpp`) pick an opening lane or high spot at the start of each round, then fight: spot
  you (`CanSee`), react, aim with some error (less with higher skill), and shoot or knife. They get around the
  map with **`world/Nav`**: a grid of every place a player can stand, with A* paths across it.
- **Adaptive bots**: after each round the bots' skill (`profile.botSkill`) moves up or down with how you did.

## Drawing
- **`DrawScene`** (`render/Scene.cpp`): the world (a Blender map, or the lobby walls) plus every fighter
  (`DrawFighter`) and tracer. In first person it skips you.
- **Your gun** (`render/ViewModel.cpp`): the first-person rifle or knife with its animations (sway, bob, recoil,
  inspect). It's drawn after clearing the depth buffer, so it's always on top and never pokes into walls.
- **Weapon models** (`render/WeaponModels.cpp`): the Blender rifle, knife and charms. Parts painted with the
  material **Paint** show the equipped skin. The skin image is a flat texture laid out along the weapon, and a
  small shader adds glow (from the image's alpha) and the Legendary shimmer.
- **The HUD and menus** (`ui/`): drawn in 2D after the 3D scene. raylib draws immediately, so every button and
  label is drawn (and checked for clicks) every frame it's on screen. `Button` returns true on the frame it's
  clicked.
- **Controllers in menus**: every `Button` remembers where it was drawn, and the D-pad moves a highlight to the
  nearest one (`ui/Widgets.hpp`).

## Online play
- **Steam does the networking** (`net/net_transport.cpp`). Players find games through Steam lobbies and send
  messages over Steam's relay, so nobody opens ports. The rest of the game only sees `net_transport.hpp`.
- **The host is in charge.** It runs the real match (bots, damage, the round clock) and sends everyone the state
  30 times a second (`S_SNAP`). Guests send their own position and look (`C_STATE`) and report hits (`C_HIT`).
  The host checks everything a guest sends before believing it (`NetHostHandle`).
- **Messages** are listed in `MsgType` (`net/Multiplayer.hpp`), with what each one carries. `Wr` writes a
  message, `Rd` reads it back in the same order. `C_` messages go from a guest to the host, `S_` messages the
  other way.
- **Smooth movement**: other players are drawn 0.1 s in the past, blending between received positions
  (`net/Interp.hpp`), so they don't jitter when packets arrive unevenly.
- **The kill cam online** uses the killer's own recording, sent to the victim (`C_KILLCLIP` / `S_KILLCLIP`), so the
  replay shows what the killer really saw.
- **The lobby online**: everyone walks around together (`C_LOBBY` / `S_LOBBY`), and the armory shows each
  player's loadout (`C_LOADOUT` / `S_LOADOUT`).
- **Versions**: players only connect when they're on the same game version and commit (`core/Version.hpp`).
  Bump **`NET_VERSION`** whenever you change any message.

## Your save file, skins and charms
- **`profile`** (`save/Profile.hpp`) is everything saved between games: coins, skins, charms, what's equipped and
  your settings. `SaveProfile()` writes it to `boltandblade_save.txt` next to the game, and `LoadProfile()` reads
  it at startup.
- **The catalogs** are in `skins/Skins.hpp`: `CATALOG` (every skin) and `CHARMS` (every charm). An owned skin is a
  `Skin` (which skin, pattern number, wear); an owned charm is a `Charm`.
- **Cases** roll a rarity (70% Common, 22% Rare, 7% Epic, 1% Legendary), then a skin of that rarity, a pattern and
  a wear (`RollSkin`, `RollCharm`).
- **Trade codes** (`MakeTradeCode`) turn a skin into a short code with a checksum, so a friend can type it in and
  a made-up code is rejected.

## How to...

### Add a skin
1. Add a painter function and an entry in `SKINS` in `tools/blender/make_skins.py`, then run
   `blender -b --python tools/blender/make_skins.py`. That writes `assets/skins/<name>.png`.
2. Add a line to `CATALOG` in `src/skins/Skins.hpp` with the same file name, the weapon and the rarity.
   **Add it at the end**: save files store skins by their position in the list.

### Add a charm
1. Add a builder to `CHARMS` in `tools/blender/make_charms.py` and run it. That writes `assets/charms/<name>.glb`.
2. Add a line to `CHARMS` in `src/skins/Skins.hpp`, **at the end**, with the same file name.

### Add a map
1. Add a builder to `MAPS` in `tools/blender/make_maps.py` and run it for that map:
   `blender -b --python tools/blender/make_maps.py -- <key>`. That writes `assets/maps/<key>.glb`, `.txt`
   (collision boxes, ramps, spawns), `_backdrop.glb` and `_light.png`.
2. Add the key to `MAP_KEYS` in `src/world/Maps.cpp`. Maps are played in that order, one per round.
3. Check it: `tools/blender/check_spawns.py` makes sure nobody can see into a spawn, and `MAPS_CHECK=1` finds
   clipping (see README, "Maps").

### Add a menu page
1. Write a `MenuSomething(int sw, int sh)` in `ui/Menus.cpp` (declare it in `ui/Menus.hpp`) that draws the page
   and handles its buttons. It runs every frame the page is open.
2. Add a value to `enum Menu` in `game/Game.hpp`, and call your function for it in the drawing part of `main()`.
3. For a new Tab menu tab, also add it to the tab list in `DrawHubTabs`.

### Add a setting that's saved
1. Add the field to `Profile` in `save/Profile.hpp`, with its default.
2. In `save/Profile.cpp`, write it in `SaveProfile` as a new `keyword value` line, and read that keyword in
   `LoadProfile`. Old save files without the line keep the default.
3. Add a control for it in `MenuSettings` (`Slider`, `Button`...).

### Add a network message
1. Add a `C_...` or `S_...` value to the **end** of `MsgType` in `net/Multiplayer.hpp`, and bump `NET_VERSION`.
2. Send it: `Wr w(C_THING); w.u8(...); transport::Send(0, w.b, true);` from a guest, or `SendAll(w, reliable)`
   from the host.
3. Read it in `NetHostHandle` (`net/Host.cpp`) or `NetClientHandle` (`net/Client.cpp`): add a `case`, read with
   `Rd` in the same order, and **check `r.ok` and every value's range** before using it.

### Add a command-line option
Options like `--fullscreen` or `--width=1920` are parsed in `main.cpp` into `game.flags`. Check one with
`game.isFlag("name")` and read its value with `game.flags["name"]`. The list of ideas is at the top of
`main.cpp`'s options section.

## Testing and debugging
- **Run from a terminal** to see raylib's log: missing files, models and textures show up there.
- **Online without a second PC**: you need two Steam accounts, one per copy of the game.
- **`PRINT_FLAGS`**: build with it defined to print the command-line options at startup.
- **Maps**: `MAPS_CHECK=1 blender -b --python tools/blender/make_maps.py` lists parts that clip into each other;
  `tools/blender/check_spawns.py` checks spawn safety.
- **Weapons**: `tools/blender/check_clipping.py` checks the weapon models.
- **Version mismatch online?** Both players need to build from the same commit. Commit or pull, then rebuild.
