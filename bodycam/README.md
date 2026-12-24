# Halden Works bodycam

Team shooter for the browser, seen through a bodycam. Built with three.js. No build step: serve this folder over HTTP and open `index.html`.

    npx serve .

## Modes

| | |
|---|---|
| Eliminate | Two sides of 2 to 5. Last side standing takes the round. |
| Bomb | One side plants at A or B, the other stops them. Sides swap half way. |
| Solo | You alone against suspects who may give up if you shout. |

Everyone but you is played by the computer. A hit to the head always kills, for both sides.

Nobody follows a route. Every bot has a nature for the whole match (pushy, careful, sly, sticks with friends, quick on the trigger) and a mood that changes with how the last round went. They choose where to go one stop at a time, stop to listen, change their mind, remember the corners where somebody was met before, and may follow you around. Each side also agrees on something at the start (rush, wait, split up, go slowly, or nothing at all), and drops what did not work.

They fight from cover: hide, lean or stand up to shoot, and move after a few looks. While one keeps you busy another may go round the side. They fire at the corner you ducked behind, reload out of sight, slow down before a blind bend, and call to each other. **Bots** in the menu sets how quickly they notice and how much of this they do.

Nothing is drawn on the screen when you are hit. The blow throws the camera away from where the shot came from, the picture tears for a moment, the sound goes dull, and a leg, an arm or the plate each take it differently. A near miss cracks past the ear on its side and the body ducks away from it.

Wounds show on the others too. A hit arm hangs or is held to the belly while they shoot one-handed, a hit leg limps, and some who go down crawl for a moment. They tap a shoulder before moving together, lower the gun when a friend crosses in front, put a hand on the wall at a corner, flinch when someone next to them drops, and may kneel to check on them afterwards.

Nobody is left lying in the open if it can be helped. When the shooting stops for a moment, a friend runs over, takes the strap of the vest and pulls the wounded one backwards into cover, pistol still up, and lets go to fight if they have to. It happens on both teams, and to you. If you end up on your back, one of the others may walk over, notice the camera and put a hand over it.

Doors swing on their hinges. Walk at one and your left hand comes off the pistol and pushes it, run at it and your shoulder does. They latch, creak, slam and give people away, for them as well as for you. Sheet steel does not stop a pistol round: it takes about a quarter off a body hit and nothing off a hit to the head.

Looking down shows your own vest, legs and boots. Small things on the floor and on tables move when shot, kicked or fallen on, and windows crack and break. All of it is put back for the next round.

If flashes bother you, set **Muzzle flash** in the menu to Softer.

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
| Plant, defuse, shout, or cuff someone close | T or Space | Voice button |
| Score, time and who is left | Tab: press for a glance, hold for the full table | Tap the top of the screen |

**Phone is the camera** (a switch in the menu on phones): turn the phone to look and aim, tilt it sideways to lean. The angle you hold it at when you start becomes level. The right thumb still turns you further. Browsers only allow this over HTTPS, and iPhones ask for permission first.

There is no crosshair, ammunition counter or health bar on purpose. The picture and the sound tell you. The menu can keep the score on screen, and can turn blood off.

## Where things are

| File | What it does |
|---|---|
| `src/main.js`, `src/quality.js` | Game loop, menus, quality levels |
| `src/match.js`, `src/hud.js` | Rounds, the bomb, radio calls, score |
| `src/soldier.js`, `src/tactics.js` | Team-mates and opponents: cover, flanking, hunting, jobs |
| `src/mind.js` | What each bot is like, where it goes next, what it remembers |
| `src/player.js` | Officer: body, camera mount, aim sway, recoil, balance |
| `src/hands.js`, `src/ik.js`, `src/weapon.js` | Reloads, hand poses, pistol |
| `src/motion.js`, `src/input.js` | Phone motion, touch, mouse and keyboard |
| `src/hostile.js` | Everyone else's body: animation, shooting, being hit |
| `src/deeds.js` | Dragging somebody into cover by the vest, and the hand that covers your lens |
| `src/ragdoll.js` | Self-balancing body: stumbling, recovering, collapsing |
| `src/bodycam.js` | Camera simulation: lens, sensor, exposure, compression |
| `src/chestcam.js` | The camera on a chest: after you fall, and when following a team-mate |
| `src/world.js`, `src/materials.js`, `src/rays.js` | Level, light, surfaces, what a bullet meets |
| `src/gait.js`, `src/legs.js` | Walking from motion capture, feet that stay where they are put |
| `src/manner.js` | How each person carries themselves, and how they flinch when a bullet comes close |
| `src/doors.js` | Doors on hinges: hands, shoulders, latches, bullet holes |
| `src/loose.js` | Things that can be knocked about, and glass that breaks |
| `src/fx.js`, `src/blood.js`, `src/paper.js` | Muzzle flash, smoke, sparks, dust, dripping water, blood, loose paper |
| `src/audio.js` | Recorded and synthesised sounds, and where they come from |
| `src/voices.js` | Who says what, and how it reaches the camera: close, through a wall, over the radio |
| `src/mic.js` | The camera's microphone, and the noise of the camera being moved |

## The picture

The room is lit once, offline, by a path tracer, and the result is stored with the building. Sun, torch and muzzle flash are added live. Standing water mirrors what the camera saw a moment ago, so people and windows show up in it, and rings run out from feet, falling cases and drips.

The camera then does what a small sensor and a cheap recorder do: a wide lens, one line of the picture after another, exposure that hunts, smeared noise in the shadows, over-sharpened edges, and compression that falls apart into blocks when things move fast.

`?q=low`, `medium`, `high` or `ultra` in the address picks the quality by hand.

## The pistol

It follows a Walther P38: 8 rounds, an open-topped slide, and cases thrown to the left. The slide opens in 11 ms and shuts by 31 ms. The gun gets three separate blows (the shot, the slide reaching its stop, the slide closing), peaks about 50 ms after the shot and is back on target after about a quarter of a second.

Now and then, more often when it is hot, a case gets stuck in the slide and the gun stops. Your hands clear it by themselves; you only have to stay alive.

## The sound

Wear headphones. A shot in the open comes from where it was fired; one behind a wall comes from the doorway its sound arrives through, duller and later. Distance changes loudness, tone, echo and the delay after the flash (343 m/s). What is behind you is muffled by your own body.

Everything passes through a model of a small microphone in a plastic case: no bass, nothing above 7 kHz, a preamp that overloads on gunshots, a gain control that collapses after them and creeps back, and a low-bitrate recorder. Turning rubs webbing on the case, stopping knocks it, and touching the camera covers the microphone.

Everybody speaks Russian: nine people and a dispatcher, 766 short recordings of shouts, whispers, coughs and pain. Your own voice comes through the chest and overloads the microphone when you shout. Others get thinner with distance, darker when they turn away, and only half understandable through a wall. Team-mates who are too far away to be heard use the radio on your vest. Your side has English subtitles (they can be turned off in the menu); the other side has none.

Licences are in `CREDITS.md`.
