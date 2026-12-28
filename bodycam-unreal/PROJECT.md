# VANTA: Halden Works (Unreal version)

The body cam shooter from `../bodycam/` (three.js), rebuilt for Unreal Engine 5. The web game stays as it is; nothing here changes it.
The goal, in the owner's words: as close to the web game as possible, or even more realistic, and "10x more bodycam realistic".

## Where it stands (25 December 2026)

The whole game is built and seen running on the owner's laptop with Unreal 5.8.4 (RTX 5060 Laptop, 1920 x 1080): factory, light, body cam picture, arms, pistol, rifle, shotgun, torch, doors, both teams, bots, rounds, bomb, effects, sound, voices, loose things, menu, pause, result, the display behind Tab. A five against five runs mostly at 70 to 95 pictures a second, 50 to 60 while you look through the telescope. (`HaldenWatch` shows less in the seconds in which it writes its series of a shot to disk; that is the writing, not the game.)

| Part | Checked how | State |
|---|---|---|
| Factory, props, soldiers, arms, pistol, sounds, voices (`Import/`) | read back and measured against the web game | works |
| Game core in C++ (`Source/HaldenWorks/Core`): movement, gun, hands, doors, chest camera, skeletons, falling bodies, sight, paths, bots, rounds, effects, sound, loose things | the same scenes played in the web code and in C++ with the same dice, every number compared (`Tools/test/run.sh parts`, `player`, `body`, `match`, `air`, `hear`, `loose`) | same decisions, shots and scores; limbs of falling bodies drift by rounding |
| Way through the game: menu, match, pause, left halfway, played again | `Tools/test/flow.sh`, with every use of memory watched | clean |
| Sound engine | `Tools/test/sound.sh`: how long each piece takes, whether a sound is missing | clean, 0.3 ms a picture |
| Camera picture (`Shaders/BodyCam.usf`, `Source/HaldenLens`) | compared with a web frame, seen on the laptop | works |
| Materials and level build (`Tools/setup/setup_halden.py`) | run on the laptop | works |
| Engine layer (`Source/HaldenWorks/Unreal`) | whole matches watched on the laptop | works |

The dice in the tests are the same on purpose, only to compare. In the game they are thrown anew every time, so nothing the bots do is planned.

Different from the web game on purpose:
- Enemies hear your footsteps. The web game meant them to, but never told them whose they were.
- Echoes are calculated for every room from its shape and materials (`Tools/export/rooms.py`), instead of one echo for all.
- Bullet marks are drawn for what was hit: craters in plaster, concrete and brick, torn holes in steel, splinters in wood (`Tools/export/holes.py`, `hwHole` in `Shaders/Air.ush`). More things count as steel (shutters, machines, cabinets, radiators).
- The debris is broken concrete and brick modelled in Blender (`Tools/export/rubble.py`), not smooth blocks.
- What comes close to the lens goes soft, as with a small fixed lens (`closeUp` in `BodyCam.usf`).
- The camera is clipped to the chest, not held at the chin: `Pose0::vest()` in `HwPlayer.h` holds where the lens sits, how the arms reach, how far the gun wanders from the middle of the picture and how loosely the clip hangs. It trembles on its clip with steps and shots. The defaults of `Pose0` are the web game's, so the comparison tests still match to the last digit; the bots keep using the eye, not the lens.
- The picture ends in the round, dark edge of a real lens (`barrel` in `BodyCam.usf`): black only in the corners, soft towards the sides, a little off centre. The lens also sees wider and bends more.
- The blue side wears washed navy (`Navy` in `make_kit`), because real black cloth in this light was a hole in the picture. Your own sleeves match it.
- The soldiers live more on their own (`Match::Setup::alive`, which the engine layer always switches on; off, everything is as in the web game). See "The soldiers" below.
- The sky has thin haze over it; the photograph alone made every damp patch mirror deep blue.

Known faults of the exported building and how they are handled, so nobody hunts for them again:
- Window and door reveals, tiled and brick walls and columns are partly wound the wrong way. Their materials draw the backs like fronts (`Backs` in `layer_instance`).
- The outer shell has real gaps at its corners, beside the gate and between hall and bay; the sun came through as rows of dots. Sixteen posts close them (`CLOSED` in `setup_halden.py`).

4K props, flush window corners (`Frames.fbx`) and ribbed glass on the wall lamps are in. Seen and good: lighter corridor and office (`Halden.Tubes`, `Halden.Bounce`, `Halden.Leak`, `Halden.LensDark`), a duller pistol (`Blunt` in `setup_halden.py`), the hanging lamp that still burns (`Halden.Bulb`). Only seen in single pictures so far: how the lamps swing.

The lines in the code are long, so a `//` put into the middle of one switches off what follows, and the compiler says nothing. That happened three times. `python3 -I Tools/test/hidden_code.py` finds it; run it before every build.

**When the picture is blurred or the camera is off:** the game is two libraries (`HaldenWorks`, `HaldenLens`) built one after the other. After a build that failed halfway they do not fit together. The game now notices (`HaldenLensShape`), leaves the camera off and says so in yellow; a build that runs to its end cures it. Close every other Unreal project before building or setting up: 16 GB is not enough for two.

## The rifle

A 7.62 bolt-action rifle with a small telescope, the second gun. It is not in the web game, so everything about it sits behind switches the comparison tests leave off (`Player::both`, `Body::arm`, `Match::Setup::rifles`). Tested in the core, built, and seen in matches on the laptop: in your hands, on the soldiers and on the floor.

- Key 3, the wheel or X takes it in hand; the menu can start you with it. After each shot the bolt has to be worked: up, back, the case jumps out, forward, down. R loads. One calm soldier on each side carries one too.
- `Core/HwRifle.h` holds the numbers: where the hands go, the strokes of the bolt, recoil, magazine. `Unreal/HaldenRifle.h` says where its twelve parts are, for your hands, the soldiers and the floor alike.
- The telescope is a second camera behind its front glass (`Unreal/HaldenScope`, `Shaders/Scope.ush`): the eye has to be behind it, or the picture goes black from the side as in a real one. It costs a second, small picture while the rifle is in hand: every fifth of a second at the hip, every picture when aimed, every second one when the computer cannot keep up. `Halden.ScopeSize` sets how large, `Halden.ScopeSave` what it does without (to measure, see `-HaldenTry`). The body camera sees it sharp and gives it its own brightness (`Sight` in `BodyCam.usf`).
- Made by `Tools/export/rifle.py` (parts), `rifle_light.py` (the light taped to the fore-end), `rifle_shape.py` (how it lies on the floor), `rifle_sound.py`. `Tools/test/rifle.cpp` with `rifle.py` beside it draws any moment of it in Blender without Unreal.
- To look at it: `HaldenTour` stops `50_rifle` to `54_scope_dark`, which photograph shot, loading and change of gun step by step.

## The shotgun

A pump-action 12 gauge, the third gun, behind the same switches as the rifle and not in the web game either.

- Key 2, the wheel or X takes it in hand, or start with it from the menu. One shell in the chamber, five in the tube under the barrel, six on its left side, twelve on the vest. The pump moves by itself after a shot, as the hands of somebody trained do it. R loads one shell after another from the side, and a click fires at any moment in between.
- **Nine pellets, each a bullet of its own** (`Core/HwShotgun.h`, `Body::hit(std::vector<Pellet>)`): 8.4 mm, 285 J each, together about 2565 J. They leave as one lump and open by about 4.6 mrad: one hole up close, a hand at fourteen metres, twice that at the far end of the hall. Every pellet is traced on its own, so some can hit the plate, one the arm and two the door frame behind. The plate stops them but not the blow. Arms and legs are counted apart from the trunk: a load into the thigh takes the leg away and does not end a life on the spot.
- `Unreal/HaldenRifle.h` says where its parts are (`FShotgun`). A shotgun that is dropped keeps the shells it had on its side: it is called `shotgun:4`.
- Every load leaves a small cluster of holes (`Air::peas`), the hull on the floor to the right and the plastic cup of the pellets a few metres on.
- Made by `Tools/export/shotgun.py` (parts), `shotgun_bake.py` and `shotgun_paint.py` (pictures), `shotgun_sound.py`. `Tools/test/rifle.cpp` with `ARM=2` draws any moment of it; `Tools/test/shotgun.sh` measures what loads do to bodies and plays whole matches.
- To look at it: `HaldenTour` stops `60_shotgun` to `67_look_down_shotgun`.

## The soldiers

All of it comes out of what each of them sees, hears and remembers, with dice thrown anew every time. Nothing is on a schedule.

- `HwLife.cpp`, `Life` (one for each soldier): lamp on in the dark and off when it gives them away, calls to each other and what follows from the answer, cover while somebody loads, a hand on a barrel that points at a friend, bandages, a sleeve across the brow. The rifle goes on the back and the pistol comes out when it has to be quick; the rifle is drawn from `Body::longM` wherever it is.
- **Nobody looks through walls** (`Life::sights`). If what they watch is behind a wall, they take the way somebody would have to come from there (`Life::through`) and watch the edge where that way comes into sight. With a wall right in front the gun goes down. At the start of a round they face the way out (`Life::place`). Measured with `life.sh`: gun up against a wall closer than two metres 12 % of the time before, 1 to 2 % now; the rest is turning round and passing by.
- **The wounded** (`Company::bleeding`, `Body::wounded`): somebody hit in the body or a limb may lie there alive for 7 to 45 seconds, out of the round but moaning, crawling, lifting a hand towards whoever stands over them. They go still by themselves, from another bullet, or because somebody walks over: **T or Space beside them**. With one of theirs you kneel, hand on the chest, one shot (with the rifle you do it standing); with one of yours a hand on the chest, and they hold on longer. Some of the others do the same, most only look. There is no sign on the screen for it.
- Torso, head and left hand travel instead of jumping (`Body::swung`, `Body::follow`). In the web game a soldier who ran one way and looked almost straight behind flipped from one side to the other in a single picture.
- `HwDrill.cpp`, the rest of `Life`: what they were taught. Wide of a corner and slowly round it, the last of a file walks a few steps backwards, a runner gets covered, backwards with the gun up when somebody is too close, left and right after a kill and only then the magazine, two who stand together do not watch the same thing. Each of them waits for its moment and may just as well not happen.
- `Match::Setup::turns`: the two sides change ends after every round. What a side remembers of the places belongs to the end it started from (`Match::den`).
- **Captured steps.** `Tools/moves/moves.ps1` takes the soldier animations that come with Unreal (rifle, pistol, empty hands, eight ways, walking, jogging, crouched), fits them to our skeleton (`make.py`) and writes `Import/data/moves.hwb`. **That file is Epic's work: it may be used in any game made with Unreal, but not handed on by itself, so it is in `.gitignore` and has to be made on each computer.** Without it the game runs on its older clips and says so in the log. With it `Game::fluid` is on: `Body::film` mixes the two nearest directions, walk into jog, upright into crouched; feet stay planted; the three parts of the back follow through one after the other (`Body::chain`), the weight wanders while standing, the gun rides on what the filmed hand does. The player has it too: chest and gun move as they were filmed for that direction and that gun (`HwRide.cpp`).
- **Steady hands** (`Player::prop`, `hush`): with something solid under the fore-end or right beside it the gun rests there by itself, wanders half as much and climbs less; aiming at rest, the breath stops for a few seconds and then has to be let out. `Tools/test/aim.sh` measures both. `Player::perch`: behind anything 0.6 to 1.2 m high, aiming brings you up just far enough to lay the gun on it, and letting go takes you down again; `aim <moves.hwb> spots` tries every piece of cover in the factory.
- `HaldenWatch` with `-HaldenFollow` takes strips of six pictures of somebody on their way, whole body, to judge how they move.
- `HaldenWatch` with `-HaldenProof` goes down behind a low wall, aims over it, fires and drops again, then plays quick rounds of one against one; the log says where both sides start, how far the gun rested and the breath held.
- A teammate's camera (`ChestCam::ahead`) is clipped on so that it looks where they are going, not at the floor; it hangs as the body falls once they are down.
- `Tools/test/film.sh` (on Windows `film.bat`) lets one soldier walk every way and measures sliding feet, sharp movements and the distance between hand and gun; `film.py` draws it. It also draws the real soldier in those poses (`draw.h`, `mesh.py`, `walk0` to `walk3`), without Unreal and without the graphics card.
- `Tools/test/life.sh` plays matches and counts all this; with `JUMPS=1` it lists everything that moves too far in one picture. `Tools/test/floor.sh` stages one of the wounded in front of you and measures hand, gun and body.

## First run

Needs Windows, Unreal Engine 5.4 or newer (names were checked against 5.6, the code is built with 5.8), Visual Studio with "Desktop development with C++" and "Game development with C++", about 25 GB free. Blender is optional: with it the setup also breaks up the debris.

1. Double-click `SETUP.bat`. It finds Unreal and Visual Studio, downloads 1.4 GB of free textures (Poly Haven, CC0), builds the code, fills the project and opens it. It can be run again at any time and carries on where it stopped.
2. Press Play in the editor, or double-click `PLAY.bat` once for the game alone (it says that it is loading; with another Unreal project or a second copy open it stops and says so, because two of them fill 16 GB of memory).

Never start the game with `-log`: it opens a black text window, and one click in it freezes the game until a key is pressed there. The log file is written without it.

If something fails, the reasons are in `Saved/halden_build.txt`, `Saved/halden_setup.txt` and `Saved/Logs/HaldenWorks.log`.

Weak graphics card: `PLAY.bat -Baked` uses the light that was baked for the web game instead of live light.
Bounced light and reflections run one step below the top, because the step costs a third of the speed and hardly shows. `-HaldenEpic` on the command line leaves them at the top.

Console (key below Esc): `HaldenPicture 0/1` Unreal's clean picture or the body cam; `HaldenReal 0..1` the web game's camera, or everything real footage has on top of it (default 1); `HaldenFrames 30` records 30 pictures a second like a real body camera, 0 every one drawn (default; the menu has the same choice under "Recording"); `Halden.LensRim` how strong the dark lens edge is (1.3; 0 none, 2 heavy), `Halden.LensBend` how much straight lines bend (0.62), `Halden.LensHigh` how much it sees from top to bottom in degrees (85); `HaldenLight 0/1` live or baked light; `HaldenAt 13 8 10` stand there; `HaldenTour` photographs the places in `Import/data/tour.json` into `Saved/HaldenTour`, each twice: `name.png` with the web game's camera for comparing, `name_real.png` with everything on. In `tour.json`, `shoot` breaks that many panes of glass first, `bullets` puts that many shots into the wall ahead, `keep` leaves things as the last stop left them. `-HaldenStops=03,30` photographs only these.

## Compare first, then improve

`HaldenWatch` plays a five against five on its own and photographs the menu, your camera and theirs into `Saved/HaldenWatch` (as a switch, `-HaldenWatch`, it also quits afterwards; frame rates go to the log). It also takes close-ups of what was hit (`_mark`) and three pictures of a shot (`shot0_a` to `c`); the rate drops for a moment while those are written, which is the test and not the game. `-HaldenTour -HaldenTry` runs every line of `Saved/try.txt` as a console command at each stop and photographs the result, for finding a good setting quickly.

`Reference/` holds the web game at the same eight places. Run `PLAY.bat -Tour`, lay the pictures side by side, fix the largest difference first. Order that saves time: does it build, does the level stand the right way round, are arms and gun in place, exposure, light, materials, haze.

## Letting Claude work in the editor

Open this folder in the Claude desktop app (or run `claude` in it) on the computer with Unreal. To let it see and drive the editor, add an Unreal MCP. `@runreal/unreal-mcp` needs no extra plugin: tick Edit > Project Settings > Python > Enable Remote Execution, then `claude mcp add unreal -- npx -y @runreal/unreal-mcp`. It gives Claude full control of the open editor, so keep the project in git. For Blender: install `uv` (`winget install astral-sh.uv`), then `claude mcp add blender -- uvx mcp-for-blender`; its add-on file (`addon.py` from github.com/ahujasid/mcp-for-blender) goes into Blender under Edit > Preferences > Add-ons > Install from Disk, then press Connect in the panel at the right of the 3D view. The exporters in `Tools/export` rebuild everything in `Import/`; `marks.mjs` draws blood and the site letters with the web game's own code, `holes.py` the bullet marks, `rubble.py` breaks the debris (in Blender), `made.mjs` renders the sounds the web game makes up as it runs, `rooms.py` works out the echo of each room, `loose.mjs` and `card.py` bring the loose things and the job cards, `extras.py` models the bomb's timer, a fired case and a chip, `creases.py` the folds of the sleeves.

## More realistic models

The props are already the full-detail originals (Nanite), not the slimmed web ones. The weakest models are the people. Free replacements need the owner's Epic login, so they are added on the laptop: Fab (inside the editor: Window > Fab) for soldiers, gear and the pistol, and MetaHuman for faces and hands. Rules:

- Free only, unless the owner says otherwise. Check that the licence allows use in a game.
- The core moves 52 named bones (`Pelvis`, `Spine`, `L_Thigh`, ... under a `root`). A new soldier needs those names, or a table from his bones to ours in `HaldenBody.cpp`; the rest pose is printed at start ("joints off by at most").
- The pistol is eight pieces with their own pivots (slide, trigger, magazine and so on, `Import/gun/pistol.json`).

## Decisions that hold

- No crosshair, health bar, ammo counter or hit markers. No blood or overlay around the edges of the screen; the dark edge of the lens is wanted, as long as people at the sides stay visible. A small HUD only while its key is held.
- One shot to the head always kills. Faces are blurred at all times.
- Made-up factory "Halden Works", made-up camera "VANTA BODY 4", no real brands.
- Voices are Russian, with English subtitles for the own side only. Blood is restrained. PC first, no touch controls.
- No slogans on screen.

## How it is built

- `Source/HaldenWorks/Core`: the game itself, plain C++ without a line of Unreal, `namespace hw`, almost line by line the web code so it can be compared. It speaks to the engine only through `hw::Host`, `hw::Audio`, `hw::Fx`.
- `Source/HaldenWorks/Unreal`: the thin layer. `HaldenBridge.h` is the only way in: it converts places and turns and keeps Unreal's macros away from the core. Core types never appear in a UCLASS header.
- `Source/HaldenLens` with `Shaders/BodyCam.usf`: the camera picture, ten steps after Unreal's own (sensor row by row, glare, exposure, lens, processor, H.264-like compression).
- `Tools/setup/setup_halden.py` writes every material, mesh setting and actor. Change it there, not by hand in the editor, or the next run undoes it. `HALDEN_REDO=1` (or `SETUP.bat -Redo`) imports everything again; `HALDEN_ONLY=materials,map` runs only those parts (pictures, materials, level, rubble, props, gun, torch, extras, people, map, data). A change in a `.ush` or `.usf` file alone needs no setup run, only a restart of the game.
- Directions: web (x, y up, z) metres becomes Unreal (x, z, y) x 100. Plan (x east, y north) becomes Unreal (x, -y). Turns: web quaternion (x, y, z, w) becomes (-x, -z, -y, w).
- Lamps are in lumens, the sun 16 lux, exposure is manual: the body camera does its own metering.
- Level pieces are not Nanite, because their materials choose texture detail themselves; props are.
