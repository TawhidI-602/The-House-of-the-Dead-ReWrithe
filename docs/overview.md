# How House of the Dead works (and how ReWrithe rebuilds it)

A map for a curious programmer. It explains, in plain language, what the original machines did, how the game's logic
is organized, how ReWrithe reproduces it as native C++, and how we know the copy is faithful. Each section ends with
links to the detailed pages. No game data is in this repository: the game needs your own arcade ROM set and 1998 PC
copy.

## 1. The original hardware

**The arcade game (1997)** runs on Sega's Model 2 board (Model 2C for this game, ROM set "Revision A"):

- **Main CPU:** an Intel i960. It runs the whole game: the task system, the creatures' logic, shooting, scoring,
  the event scripts.
- **Geometry coprocessor ("TGP"):** a Fujitsu MB86235 running a small program the game uploads at boot. The i960 does
  almost no 3D math itself. Distances, directions, angles, sine and cosine, the camera matrix and every object's
  transform are requests to this chip, answered through a FIFO. Exact float32 results from it are what make the
  arcade's movement exact. See [coprocessor.md](coprocessor.md).
- **Video:** a hardware polygon renderer that sorts polygons by a per-polygon key rather than using a per-pixel depth
  buffer, plus a 2D layer for the HUD and text. The game builds display lists and the hardware draws them.
- **Sound board:** a separate Motorola 68000 running its own program, driving a Sega/Yamaha SCSP sound chip with
  sample ROMs. The main CPU sends it short commands over a serial link ("play sound 0x..."). See
  [teaser_status/sound_board.md](teaser_status/sound_board.md).
- **Input:** the light guns report as screen positions plus trigger and reload; the game reads them once per frame.

**The PC port (1998)** is a different compile of nearly the same source: the same routines in the same order, the same
tables, the same logic, with the platform parts swapped. There is no geometry coprocessor (the PC does the math in
x87 floating point), its sound is sample files plus CD audio, it draws with a depth buffer and lower-detail models,
and it adds things: **PC Mode** (pick a character with its own hit points, magazine, damage and reload time) and
**Boss Mode**. Its task header is two words larger, so every object field moves 8 bytes. Details: [formats.md](formats.md)
(file formats and the PC install), [pcmode.md](pcmode.md), [decompilation.md](decompilation.md).

The project reproduces three behaviors exactly: **A** (the arcade), **PA** (the PC's Arcade Mode) and **PM** (the PC's
PC Mode). PA and PM are the same PC code; it tests one front-end state value to tell them apart.

## 2. How the game logic is structured

The game is a cooperative multitasking system. There are no threads: a frame (1/60 s) runs a list of small **tasks**,
each a routine that runs to completion and is called again next frame.

- **Tasks and objects.** A task is a record in a heap with a routine pointer, a priority and its own state. Creatures,
  props, the camera, the input reader, shake and sky effects are all tasks. Creating, running and killing tasks is in
  [`src/port/tasks.cpp`](../src/port/tasks.cpp).
- **Frame flow.** A mode routine runs the game; each frame it runs the task group, the shot test, the attack slots
  (how many creatures may attack at once) and the difficulty adjustment ([`game_flow.cpp`](../src/port/game_flow.cpp)).
- **Events and routes.** A chapter is a script. Each stage runs an **event script**: a list of instructions (spawn
  this creature, wait until the area is clear, play this cut-scene, branch to this route) run by an interpreter that
  yields at WAIT instructions. The player's choices (saving a hostage, picking a fork) pick the route
  ([`event.cpp`](../src/port/event.cpp); the opcode list is in [formats.md](formats.md)).
- **Creatures.** Every creature has a type, a body made of a tree of parts (each with a hit sphere), motions with blending,
  and a behavior routine ("kind"). Shared pieces: [`creature.cpp`](../src/port/creature.cpp) (bodies, parts, motions),
  [`enemy.cpp`](../src/port/enemy.cpp) and the `enemy_*.cpp` family (walkers, dogs, bats, frogs, researchers, guards),
  the per-chapter kinds `ch2_kinds.cpp` to `ch4_kinds.cpp`, and [`attack_slots.cpp`](../src/port/attack_slots.cpp).
  Names (romaji versus the official ones) are in [names.md](names.md).
- **Bosses.** One file each: [`boss_chariot.cpp`](../src/port/boss_chariot.cpp), `boss_hangedman.cpp`, `boss_hermit.cpp`,
  `boss_magician.cpp`. Their fights are state machines with phases that depend on damage.
- **Shooting and damage.** A shot becomes a ray; the shot test walks candidate objects, their parts and the scene's
  quads, sorts the hits and takes the nearest ([`shooting.cpp`](../src/port/shooting.cpp),
  [`shooting_ray.cpp`](../src/port/shooting_ray.cpp)). Hits go to [`damage.cpp`](../src/port/damage.cpp), which decides
  part damage, blow-offs, bleeding and the kill.
- **Camera.** The game is on rails. A camera task follows scripted paths and switches between camera modes at stops and
  in cut-scenes. It is the camera that turns to whoever is attacking ([`camera.cpp`](../src/port/camera.cpp)).
- **Scoring and ranking.** Score lives in the player's block with a floor at zero; the awards (kills, part hits, rescues,
  getting hit) come from the callers. Name entry and the ranking screens follow the end of the game
  ([`chapter_clear.cpp`](../src/port/chapter_clear.cpp), [`ending.cpp`](../src/port/ending.cpp), and the table in
  [decompilation.md](decompilation.md)).
- **Players.** [`player.cpp`](../src/port/player.cpp) and friends: lives, reload, hit reactions, joining mid-game.

All of that is the C++ in [`src/port/`](../src/port/). The headers in `src/port/decl/` declare each group's routines.

## 3. How ReWrithe reproduces it

**No CPU is emulated.** The arcade's i960 code and the PC's x86 code were studied (disassembled and decompiled with
Ghidra and our own scripts) and then **ported by hand to C++, one routine per original function**, keeping the original
names, tables, random-number call order and frame timing. The coprocessor's program is not run either: each function
it provides is reimplemented and checked bit for bit.

The key design decisions ([port.md](port.md)):

- **One template, two programs.** Every routine is a member function of `Game<P>`, written once. `Game<Arcade>` and
  `Game<Pc>` are the two instantiations; where the programs differ, both forms live in the same routine as
  `if constexpr (P::pc)`.
- **Original memory layout.** Structures are read and written at their original addresses in a mapped address space
  ([`src/port/mem.h`](../src/port/mem.h)). Types are generated from one description (`tools/ghidra/types.tsv`) into
  [`types.h`](../src/port/types.h), with each field's arcade and PC offset. Nothing is translated, so recorded memory
  from the original loads straight into the port.
- **The runtime host.** [`src/game/runtime.cpp`](../src/game/runtime.cpp) maps the player's files into that address
  space, implements the task loop and heap, and runs one game frame every 1/60 s. Everything the original did with
  hardware (drawing, sound, input, vblank) goes through small adapters in `src/game/`. See [runtime.md](runtime.md).

**What is emulated:** only the **sound board**. The arcade's 68000 sound program and SCSP are run by a small emulation
built on permissively licensed cores with a thin shim ([`src/audio/`](../src/audio/)), because that program is the
sound; it is the authentic sound option, with the PC's sound files as the alternative.

**Proving faithfulness** ([proof.md](proof.md)): the port is compared with recorded runs of the originals.

- **Routine captures.** MAME (for the arcade) is run headless with a debugger script that records all of work RAM and
  the coprocessor calls at a routine's entry and exit. The harness [`hotd_proof`](../src/proof/main.cpp) replays each
  capture through the port's routine and requires the same bytes. The cases are in
  [`src/proof/cases/`](../src/proof/cases/), one `.inc` per system and version.
- **PC records.** The same format is recorded from the real 1998 executable under a harness
  ([pc-harness.md](pc-harness.md)), so PA and PM are checked against the PC itself.
- **Whole-game differential.** The runtime replays a recorded MAME run frame by frame and compares game state after every
  frame, for all four chapters and the ending. The baselines also show up as end-of-run score checks in the tests.
- **Tests.** `tools/run_tests.*` runs a unit layer, module runs (headless, muted) and translation checks; see
  [testing.md](testing.md), [soak.md](soak.md) and [testing_checklist.md](testing_checklist.md). Rule of the project: a
  failing check means fixing the code, never loosening the check.

A map of what has been decompiled and how far: [decompilation.md](decompilation.md). Things the original leaves unused:
[cut_content.md](cut_content.md), [dead_code.md](dead_code.md).

## 4. Rendering, sound, input, network, VR, Android

- **Rendering** ([`src/render/`](../src/render/), models and textures in [`src/assets/`](../src/assets/)). One OpenGL 3.3
  renderer, with an OpenGL ES / DirectX (ANGLE) fallback for old PCs ([renderer_backends.md](renderer_backends.md)).
  It draws the **arcade models** (more detailed, from the ROM set) or the **PC models**, as the player chooses. The two
  worlds need different visibility rules:
  - **Arcade Sort** (the default for arcade models): the arcade hardware orders polygons by a 16-bit key rather than
    by distance per pixel, so overlapping geometry hides itself in a particular way. ReWrithe reproduces that by giving
    every polygon its arcade key as its depth, so the picture matches MAME.
  - **The depth-key fix** ([performance.md](performance.md), "Early depth test for Arcade Sort"): the key used to be written
    from the pixel shader, which disables the GPU's early depth test. It now comes from the vertex depth (all three
    corners get the same value), with the same pictures and faster draws.
  - **PC models** use a normal depth buffer, as the 1998 PC did. Mods choose their own ([modding.md](modding.md)).
- **Sound.** The arcade sound board emulation, or the PC's sound files and CD music (OGG here); same cue numbers in both
  ([`src/audio/`](../src/audio/), [`src/game/audio.cpp`](../src/game/audio.cpp), the jukebox).
- **Input and light guns.** The mouse, keyboard, pads (gyro aim) and light guns (IR, Sinden, CRT guns) all become
  the same per-player gun record the original's input task reads ([`pads.cpp`](../src/game/pads.cpp),
  [`lightguns.cpp`](../src/game/lightguns.cpp), [`keybinds.cpp`](../src/game/keybinds.cpp)). Wii Remotes:
  [wiimotes.md](wiimotes.md).
- **Online co-op** ([netplay.md](netplay.md), [online_howto.md](online_howto.md), [`src/net/`](../src/net/)). The game is
  deterministic, so only inputs travel: **lockstep** with a short input delay, plus **rollback** (8 frames) so lag
  does not stall play. A **Join Code** packs the host's address, port and password into 16 symbols; the connection is peer
  to peer with no server of ours. Both PCs must have the same game files.
- **VR** ([vr.md](vr.md), [`src/vr/`](../src/vr/)). The game's camera stays in charge; the headset's pose rides on top and the
  controller is the gun. A desktop preview backend and an OpenXR one exist. Experimental.
- **Android / Meta Quest 3** ([quest.md](quest.md), [`android/`](../android/)). A standalone APK of the same game using OpenGL ES
  and OpenXR. Experimental.
- **Other platforms:** Linux, Steam Deck and macOS ([porting.md](porting.md)).

## 5. What ReWrithe adds

The faithful game is the base. Everything below is ours and is kept out of the proofs' way (extra hooks are null outside
their mode, so the original behavior is untouched).

| Addition | Where | Docs |
|---|---|---|
| Survival Mode (rounds, points, perks) | `src/game/survival.*` | [survival.md](survival.md), [weapons.md](weapons.md) |
| Horde Mode (many more creatures; Experimental) | `src/game/horde.*` | [horde.md](horde.md) |
| The Typing of the Dead 0 (Experimental) | `src/game/typing*.cpp`, `data/typing/` | [typing.md](typing.md) |
| PC Mode and Boss Mode (the 1998 PC's rules) | `src/port/` PC forms, `src/game/frontend_pcmode.cpp`, `bossmode.*` | [pcmode.md](pcmode.md) |
| 1 to 4 players, CPU teammates | `src/port/coop4.*`, `src/game/bot.*` | [coop4.md](coop4.md) |
| Menus: Remake style and Classic PC style, options, languages | `src/game/frontend*.cpp`, `menu_*.cpp`, `lang.*` | [menu_remake.md](menu_remake.md), [translating.md](translating.md) |
| Mods (textures, models, built-in effects) | `src/assets/mods.*`, `src/game/cosmods.*` | [modding.md](modding.md), [mods.md](mods.md) |
| Sonic Mode, CRT filter, gamma, crosshairs, photo mode, gallery, cut-scene viewer | `src/game/`, `src/render/` | README, [subtitles.md](subtitles.md), [spanish.md](spanish.md) |

## 6. Start reading here

An order that builds up from the data to the game:

1. [`src/port/types.h`](../src/port/types.h) and [`mem.h`](../src/port/mem.h): the original's structures and the address
   space. Everything else reads these.
2. [`src/port/game.h`](../src/port/game.h): the `Game<P>` template, the list of every ported routine.
3. [`src/port/tasks.cpp`](../src/port/tasks.cpp) then [`game_flow.cpp`](../src/port/game_flow.cpp): how a frame runs.
4. [`src/port/event.cpp`](../src/port/event.cpp): the script interpreter that drives a chapter.
5. [`src/port/creature.cpp`](../src/port/creature.cpp) and [`enemy.cpp`](../src/port/enemy.cpp): bodies and a standard enemy
   frame; then [`shooting.cpp`](../src/port/shooting.cpp) and [`damage.cpp`](../src/port/damage.cpp) for what a shot does.
6. [`src/port/camera.cpp`](../src/port/camera.cpp): the rail camera and its modes.
7. [`src/game/runtime.cpp`](../src/game/runtime.cpp) and [`runtime.h`](../src/game/runtime.h): how the port is hosted
   (memory mapping, the task loop, adapters for drawing and sound).
8. [`src/proof/main.cpp`](../src/proof/main.cpp) with one file from [`src/proof/cases/`](../src/proof/cases/): how a
   routine is checked against a recording.

Then pick a boss (`boss_chariot.cpp` is the friendliest), or follow a docs page from the sections above.

## 7. Glossary

- **A / PA / PM:** the arcade; the PC's Arcade Mode; the PC's PC Mode.
- **Model 2 / Model 2C:** Sega's arcade board family; 2C is the variant this game uses.
- **i960:** the arcade's main CPU. **68000 + SCSP:** the sound board's CPU and sound chip.
- **TGP / coprocessor:** the geometry coprocessor (Fujitsu MB86235) that does the arcade's 3D math.
- **Task / task group:** a small routine run once a frame; a group is the frame's list of them.
- **Event / event script / route:** the chapter's script of spawns, waits and branches; a route is one path through it.
- **Kind:** the behavior routine and type number of a creature or prop in the event scripts.
- **Part / part tree / hit sphere:** a creature's body pieces, their hierarchy, and the spheres a shot is tested against.
- **Attack slots:** the limit on how many creatures attack at once.
- **Boundary (in proofs):** a call out of the routine being tested; the recording replays its effect.
- **Capture / record / baseline:** a recorded routine call or run from the original; a baseline is an end-of-run number that
  must stay the same.
- **HOTDREC1:** the state-record file format shared by the MAME and PC recorders.
- **Arcade Sort / Depth Buffer:** the two ways of deciding which polygon is in front ([modding.md](modding.md)).
- **Lockstep / rollback:** every PC runs the same game from the same inputs; rollback rewinds a few frames when late
  inputs arrive.
- **Join Code:** the 16-symbol code a host gives to friends for online co-op.
- **Sonic Mode:** a game-speed preset (README). **Boss Mode:** the PC port's boss-only game.
- **PC Mode characters:** the 1998 PC's per-player stat sets ([pcmode.md](pcmode.md)).
- **Experimental / Proof of Concept:** the label on modes shipped before they are polished (Horde, TotD 0, VR).
