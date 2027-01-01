# Modes

Sonic Mode, four players, The Typing of the Dead 0, Horde and game speed. Back to the [front page](../../README.md).

## Sonic Mode, 4 players, game speed

- **Custom Soundtracks:** drop .mp3 / .ogg / .wav files into the `Custom Soundtracks` folder, then Options > Audio picks the music of each chapter, the bosses, the Magician and the ending credits (docs/modding/music.md).
- **Mods:** folders in `mods\<category>` (drop a mod into the folder it belongs to; `mod.ini` is optional, `mods.log` lists problems; or `data\mods` / the settings folder's `mods`); switched on, ordered
  and set up on Options > Mods (per PC: each mod's row switches it On / Off, **Settings >** opens its own page). How
  to make one: the [Modding Guide](../modding.md), a page and tutorial for every kind of mod (an example in `mods\textures\example`, off by default). Visual only.
- **Ragdoll mod** (built in, off by default; like the HOTD Remake): dead zombies fall as ragdolls, and shooting a body
  slides it over the floor; bodies stop at walls and doors and push each other. Settings: Friction (Rough / Normal /
  Smooth), Bodies Stay, Gravity. Scores and online play are unaffected.
- **Texture packs / custom models:** a kind of mod; how to make one: [docs/mods.md](../mods.md).
- **Sonic Mode** (main menu or Options > Gameplay): Off, Frenzy (x1.2), Overkill (x1.5), Nightmare (x1.5, bosses faster
  still, the Magician the fastest); cut-scenes and voices at the normal speed; a separate top 10 per mode.
- **4 players (experimental):** pick 3 or 4 on the players' quick choice (or More Modes > Co-op); players 3 and 4 use a gamepad (or a
  mouse / light gun of their own) or the keyboard (player 3: W A S D aim, F fire, R reload, 3 start; player 4: I J K L
  or keypad 8 4 5 6 aim, H / keypad 0 fire, Y / keypad . reload, 4 start); empty seats can be CPU teammates (Easy / Normal / Hard). In the cut-scenes with room,
  players 3 and 4 stand there as Rogan 2 and G 2 (a few scenes still show two bodies). With 3 / 4 players the creatures
  take more shots (Advanced: 4P Enemy Toughness, 4P Boss Hit Points). Online: up to 4 PCs, 1 or 2 seats each.
  Design and limits: [docs/coop4.md](../coop4.md).
- **Game speed** (Options > Video): **Auto** (default) runs the game at the arcade's 57.52 Hz, and PC Mode at 60 Hz as
  the PC did; Arcade and 60 Hz force one of them. **Frame rate** and vsync set how often the picture is drawn, and
  **Smooth Motion** blends frames between game ticks so that motion stays even on any monitor (the main menu's live
  background too).
- **VRR (G-Sync / FreeSync)** (Options > Video, default Off): variable refresh rate, for a G-Sync / FreeSync display. On: each game frame
  is shown exactly once at the game's own rate (57.52 Hz, or 60 in PC Mode / at 60 Hz), Vsync and Smooth Motion off,
  and Borderless covers the display exactly so the driver's fullscreen flip (and with it G-Sync / FreeSync) can engage.
  The trade-off: Off keeps Borderless one pixel taller than the display, because a window that covers the display
  exactly is taken out of the desktop compositor and screen recorders' *window* capture (OBS) shows nothing; with VRR
  on, capture the display instead. Display Mode: Fullscreen (exclusive) also works with it. `launcher.ini` `vrr=1`,
  `--vrr 1`.
- **CRT filter** (Options > Video > CRT Filter): Off, Arcade Monitor, Consumer TV, Sharp Scanlines or Custom; aiming follows
  the screen's curvature.

## The Typing of the Dead 0 (Experimental)

The House of the Dead played by typing, after SEGA's The Typing of the Dead (2000). **Experimental / proof of
concept:** playable from Chapter 1 to the ending, but rough (placeholder HUD look, offline only, keyboard only).

- **Start it:** main menu > More Modes > **The Typing of the Dead 0** (or `hotd.exe --totd`).
- **Play:** type the word over an enemy to shoot it; its first letter locks on, each correct letter is a shot. Bats and
  thrown axes / knives get a letter or two and break into the word you are typing. Escape drops the lock (with no lock:
  pause). Options > Difficulty sets the word lengths; Sonic Mode works and has its own top 10s.
- **Tuning:** `data\typing\typing.ini` (word lengths per difficulty, the dictionary, how slowly thrown things fly, the
  grades); the word lists are in `data\typing\default\`. A mod can ship its own `typing.ini`. Details:
  [docs/typing.md](../typing.md).
- **Live WPM and statistics:** Options > Gameplay > Typing of the Dead 0: a live WPM / accuracy line (off by default)
  and a Statistics page (this session and all games: WPM, accuracy, words, your most missed keys and words).
- **Word packs, Practice, Mutators, Speak the Words:** your own word lists in `data/typing/packs` (one word or phrase
  a line; `order = text` in a pack.ini types a text in order), mixed on Options > Gameplay > Typing of the Dead 0 >
  Word Packs; More Modes > The Typing of the Dead 0 > Practice (words float by, no attacks); Mutators (long / short
  words, one life, no Backspace, double speed, reversed words: no high score table); Speak the Words (the system's
  voice reads each new word, off by default). `docs/typing.md`.
- Some rules and features were inspired by Tenome's [The Typing of the Dead EX – Modern Community
  Patch](https://github.com/Tenome/Typing-of-the-Dead-EX) (MIT): its notes on SEGA's TotD, its statistics, word packs,
  in-order typing, practice, mutators and model packs, and the patch as the inspiration for our Photo Mode (F8)
  (ideas only).

## Horde Mode (Experimental)

The arcade game from Chapter 1 to the ending (its story, rescues, bosses and routes) with many more zombies at once,
after HOTD1 Remake's Horde mode. **Experimental / proof of concept:** playable, but the extra creatures' places and
numbers are still being tuned (local games only: online co-op starts without it).

- **Start it:** main menu > More Modes > **Horde** (or `hotd.exe --horde-mode [low|normal|high]`); **Horde Size** below
  it: Low, Normal or High. Own top 10 (High Scores > Horde).
- **Weapons:** Survival's guns (SMG, assault rifle, double pistols, shotgun, the Magician's Hand) drop from some kills,
  crates and saved researchers (and wait in Chapter 4's bonus room); shoot a pickup to take it. A gun you already have
  gets ammo (no switch); your weapons stay after a continue. **Upgrades** (Quick Reload, Big Mag, Max Ammo) come from
  some crates, from saving every researcher of a chapter and from a chapter without losing a life. Details:
  [docs/horde.md](../horde.md), [docs/weapons.md](../weapons.md).
- Some creatures already stand at a stop when you arrive, and Survival's cut creatures appear among the extra ones.
