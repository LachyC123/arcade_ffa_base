# Halden Works bodycam

First-person police bodycam game for the browser, built with three.js. No build step: serve this folder over HTTP and open `index.html`.

    npx serve .

## Controls

| | Keyboard and mouse | Touch |
|---|---|---|
| Move | W A S D | Left thumb |
| Run | Shift | Push past the ring |
| Look | Mouse | Right thumb |
| Aim | Right button | Aim button |
| Fire | Left button | Fire button |
| Lean | Q, E | |
| Reload | R | Magazine button |
| Check the magazine | G | |
| Crouch | C | Arrow button |
| Torch | F | Torch button |
| Shout, or cuff someone close who has given up | T or Space | Voice button |

There is no crosshair, ammunition counter or health bar on purpose. The picture and the sound tell you.

## Where things are

| File | What it does |
|---|---|
| `src/main.js` | Game loop, menus, quality levels |
| `src/player.js` | Officer: body, camera mount, aim sway, recoil, balance |
| `src/hands.js`, `src/ik.js`, `src/weapon.js` | Reloads, hand poses, pistol |
| `src/hostile.js` | Suspects: decisions, animation, being hit |
| `src/ragdoll.js` | Self-balancing body: stumbling, recovering, collapsing |
| `src/bodycam.js` | Camera simulation: lens, sensor, exposure, compression |
| `src/world.js`, `src/materials.js` | Level, light, surfaces |
| `src/fx.js`, `src/audio.js` | Muzzle flash, smoke, dust, sound |

Licences are in `CREDITS.md`.
