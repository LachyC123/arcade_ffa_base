# VANTA: Halden Works (Unreal version)

The body cam shooter from `../bodycam/` (three.js), rebuilt for Unreal Engine 5. The web game stays as it is; nothing here changes it.
The goal, in the owner's words: as close to the web game as possible, or even more realistic, and "10x more bodycam realistic".

## Where it stands

Built and seen running on the owner's laptop with Unreal 5.8.4 (RTX 5060 Laptop, 1920 x 1080) on 24 December 2026: factory, light, body cam picture, arms, pistol, torch, doors. About 62 pictures a second with the settings in `Config` (39 with everything at its highest).

Written after that and **not yet built or seen in Unreal**: soldiers of both teams, your own legs and shadow, the bots and the rules of a round, bomb and painted sites, blurred faces, menu, pause, result and the display behind Tab.

| Part | Checked how | State |
|---|---|---|
| Factory, props, soldiers, arms, pistol, sounds, voices (`Import/`) | read back and measured against the web game | exported |
| Game core in C++ (`Source/HaldenWorks/Core`): movement, gun, hands, doors, chest camera, skeletons, falling bodies, sight, paths, bots, rounds | the same scenes played in the web code and in C++ with the same dice, every number compared (`Tools/test/run.sh parts`, `player`, `body`, `match`) | same decisions, shots and scores in 18 whole matches; limbs of falling bodies drift by rounding |
| Way through the game: menu, match, pause, left halfway, played again | `Tools/test/flow.sh`, with every use of memory watched | clean |
| Camera picture (`Shaders/BodyCam.usf`, `Source/HaldenLens`) | compared with a web frame, seen on the laptop | works |
| Materials and level build (`Tools/setup/setup_halden.py`) | run on the laptop; the parts for people, bomb and marks only against a stand-in for the editor | works; new parts not run |
| Engine layer (`Source/HaldenWorks/Unreal`) | first half built by Unreal 5.8; soldiers, menu and display only against hand-written stand-ins for Unreal's headers | second half not built |

The dice in the tests are the same on purpose, only to compare. In the game they are thrown anew every time, so nothing the bots do is planned.

**Not carried over yet**, in this order: muzzle flash, dust, sparks and blood (`fx.js`, `blood.js`), sound and voices (`audio.js`, `mic.js`, `voices.js`), loose things that react to shots (`loose.js`). One difference on purpose: enemies hear your footsteps, which the web game meant them to but never told them whose they were.

Seen on the laptop and still to do: sleeves shine like satin (new crease map and rougher cloth are in, not seen yet), a glaring white edge in the washroom, white dots at the corners of the office windows, corridor and office a little dark.

## First run

Needs Windows, Unreal Engine 5.4 or newer (names were checked against 5.6, the code is built with 5.8), Visual Studio with "Desktop development with C++" and "Game development with C++", about 25 GB free.

1. Double-click `SETUP.bat`. It finds Unreal and Visual Studio, downloads 1.4 GB of free textures (Poly Haven, CC0), builds the code, fills the project and opens it. It can be run again at any time and carries on where it stopped.
2. Press Play in the editor, or double-click `PLAY.bat` for the game alone.

If something fails, the reasons are in `Saved/halden_build.txt`, `Saved/halden_setup.txt` and `Saved/Logs/HaldenWorks.log`.

Weak graphics card: `PLAY.bat -Baked` uses the light that was baked for the web game instead of live light.
Bounced light and reflections run one step below the top, because the step costs a third of the speed and hardly shows. `-HaldenEpic` on the command line leaves them at the top.

Console (key below Esc): `HaldenPicture 0/1` Unreal's clean picture or the body cam; `HaldenReal 0..1` the web game's camera, or everything real footage has on top of it (default 1); `HaldenFrames 30` records 30 pictures a second like a real body camera, 0 every one drawn (default); `HaldenLight 0/1` live or baked light; `HaldenAt 13 8 10` stand there; `HaldenTour` photographs the places in `Import/data/tour.json` into `Saved/HaldenTour`, each twice: `name.png` with the web game's camera for comparing, `name_real.png` with everything on.

## Compare first, then improve

`HaldenWatch` plays a five against five on its own and photographs the menu, your camera and theirs into `Saved/HaldenWatch` (as a switch, `-HaldenWatch`, it also quits afterwards; frame rates go to the log). `-HaldenTour -HaldenTry` runs every line of `Saved/try.txt` as a console command at each stop and photographs the result, for finding a good setting quickly.

`Reference/` holds the web game at the same eight places. Run `PLAY.bat -Tour`, lay the pictures side by side, fix the largest difference first. Order that saves time: does it build, does the level stand the right way round, are arms and gun in place, exposure, light, materials, haze.

## Letting Claude work in the editor

Open this folder in the Claude desktop app (or run `claude` in it) on the computer with Unreal. To let it see and drive the editor, add an Unreal MCP. `@runreal/unreal-mcp` needs no extra plugin: tick Edit > Project Settings > Python > Enable Remote Execution, then `claude mcp add unreal -- npx -y @runreal/unreal-mcp`. It gives Claude full control of the open editor, so keep the project in git. For Blender: install `uv` (`winget install astral-sh.uv`), then `claude mcp add blender -- uvx mcp-for-blender`; its add-on file (`addon.py` from github.com/ahujasid/mcp-for-blender) goes into Blender under Edit > Preferences > Add-ons > Install from Disk, then press Connect in the panel at the right of the 3D view. The exporters in `Tools/export` rebuild everything in `Import/`; `marks.mjs` draws bullet holes, blood and the site letters with the web game's own code, `extras.py` models the bomb's timer, a fired case and a chip, `creases.py` the folds of the sleeves.

## More realistic models

The props are already the full-detail originals (Nanite), not the slimmed web ones. The weakest models are the people. Free replacements need the owner's Epic login, so they are added on the laptop: Fab (inside the editor: Window > Fab) for soldiers, gear and the pistol, and MetaHuman for faces and hands. Rules:

- Free only, unless the owner says otherwise. Check that the licence allows use in a game.
- The core moves 52 named bones (`Pelvis`, `Spine`, `L_Thigh`, ... under a `root`). A new soldier needs those names, or a table from his bones to ours in `HaldenBody.cpp`; the rest pose is printed at start ("joints off by at most").
- The pistol is eight pieces with their own pivots (slide, trigger, magazine and so on, `Import/gun/pistol.json`).

## Decisions that hold

- No crosshair, health bar, ammo counter or hit markers. No blood or overlay around the edges of the screen. A small HUD only while its key is held.
- One shot to the head always kills. Faces are blurred at all times.
- Made-up factory "Halden Works", made-up camera "VANTA BODY 4", no real brands.
- Voices are Russian, with English subtitles for the own side only. Blood is restrained. PC first, no touch controls.
- No slogans on screen.

## How it is built

- `Source/HaldenWorks/Core`: the game itself, plain C++ without a line of Unreal, `namespace hw`, almost line by line the web code so it can be compared. It speaks to the engine only through `hw::Host`, `hw::Audio`, `hw::Fx`.
- `Source/HaldenWorks/Unreal`: the thin layer. `HaldenBridge.h` is the only way in: it converts places and turns and keeps Unreal's macros away from the core. Core types never appear in a UCLASS header.
- `Source/HaldenLens` with `Shaders/BodyCam.usf`: the camera picture, ten steps after Unreal's own (sensor row by row, glare, exposure, lens, processor, H.264-like compression).
- `Tools/setup/setup_halden.py` writes every material, mesh setting and actor. Change it there, not by hand in the editor, or the next run undoes it. `HALDEN_REDO=1` (or `SETUP.bat -Redo`) imports everything again; `HALDEN_ONLY=materials,map` runs only those parts (pictures, materials, level, props, gun, extras, people, map, data).
- Directions: web (x, y up, z) metres becomes Unreal (x, z, y) x 100. Plan (x east, y north) becomes Unreal (x, -y). Turns: web quaternion (x, y, z, w) becomes (-x, -z, -y, w).
- Lamps are in lumens, the sun 16 lux, exposure is manual: the body camera does its own metering.
- Level pieces are not Nanite, because their materials choose texture detail themselves; props are.
