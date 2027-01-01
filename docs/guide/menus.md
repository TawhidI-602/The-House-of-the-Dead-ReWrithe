# Menus, screens and picture options

What every menu page does, the Gallery, the Jukebox, Photo Mode, the secrets, crosshairs, the CRT filter and gamma. Back to the [front page](../../README.md).

## The menu

The game's menu is the 1998 PC version's own (its pictures, the bony-hand cursor, the font, the click and the menu
music, read from your PC files), reorganised:

- **Menu Style** (Options > Video, `menustyle=` in launcher.ini, `--menu-style classic|remake`): **Remake** (the
  default) or **Classic PC** (the 1998 PC menu, 4:3). Remake is a modern, widescreen menu laid out like The House of the
  Dead: Remake's (the logo at the top with the "ReWrithe" wordmark on it, the items on torn paper strips in a dark torn panel, settings as paper tabs with rows and
  bloody-handprint switches, key / pad prompts at the bottom right) drawn from your PC files' art and the game's own
  attract running live behind the menu (its 3D only, muted, grey and dark; without the arcade files: the mansion
  hall picture). Same items, settings and actions as Classic. Keys: Up / Down choose, Enter / A accept, Esc / B back,
  Left / Right change a setting, Q / E (or the shoulder buttons) change tabs; the mouse shows the bony hand. A short
  choice (Models, Aspect, Display, Sound, Blood Color, Difficulty ...) opens a small dropdown list on a click / Enter /
  A. The background starts on the story's desk / telephone shot (a still of it while the attract loads) and
  cross-fades between scenes. High Scores, Chapter Select, Jukebox and PC Mode have Remake layouts too; the Gallery
  has its own Resident Evil-like page in this style (see Gallery). Details: docs/menu_remake.md.
- **Display** (Options > Video, `display=` in launcher.ini): the monitor the game shows on; applied at once, used at the
  next start (missing: the primary monitor).
- **Start-up**: with the game files known the game goes straight to the SEGA logo and the menu (no setup page); only
  when the files are missing or wrong a short "Find your game files" page asks for them.

- **Main menu** (menu2: grouped): Arcade (the whole game from Chapter 1), PC Mode, Boss Mode, **More Modes** (Chapter Select: the four chapters with the PC's boss
  portraits, the ending after Chapter 4; Co-op: Local 2 Players,
  Local 4 Players, Online Co-op, computer teammates; Sonic Mode: click for the next preset), **Extras** (Gallery, Jukebox), High Scores (the
  arrows turn the tables: arcade, each Sonic Mode preset, the same for 4 players), Options, Quit (it asks "Are you
  sure?"; Esc / a pad's B there is No).
- **Players' quick choice**: Arcade, Chapter Select (after the chapter), Boss Mode (after the boss) and PC Mode ask
  "Players 1 2 3 4" with Human / CPU for each extra player; the last choice is remembered and Start is already
  selected, so one press (Enter / A / a click) plays. Keys 1-4, Q / E or a pad's LB / RB change the count; Esc / B goes
  back. 3-4 players are the experimental 4 players mode. Online games skip it.
- **On every page**: a help line for the item under the hand and, at the very bottom, the controls (mouse / arrows /
  pad to point; click / Enter / A to choose; Esc / B to go back). On the settings pages the whole row is the button;
  a grey row says why it does nothing right now (e.g. Vsync while the frame rate is Unlimited); a row ending in ">"
  opens another page. Experimental features carry a small **EXPERIMENTAL** tag: 4 players, light guns,
  custom blood (and online with 3-4 PCs).
- **Options**: the PC's Options screen (difficulty, lives, continues, auto reload, blood color, volume sliders,
  resolution; Lives and Auto Reload are one setting for every player, players 3 / 4 too; Controller
  Config opens Controls), and a strip of tabs, one page each: **Video** (models, aspect, menu style, Live Background, fullscreen,
  resolution (the desktop's shape first; Show All for the rest), frame rate, menu frame rate, vsync, smooth motion,
  CRT filter, **Crosshairs >** the Firing Range), **Audio** (Music Source and Sound Effects Source chosen apart, effects and music volume bars,
  music, menu music), **Controls** (each player's input, Keys & Buttons, the controller pages, Light Guns (Assign),
  light gun type, Shot Flash, Gun Border, calibration), **Gameplay** (blood color incl. custom Red / Green / Blue bars,
  auto reload, **Free Play** (PC Mode's continues never run out; arcade games are always free play), the cheats
  **Invincibility** and **Infinite Ammo** (Off at every start, never saved, never online; a game with one on gets no
  high score), Score Display,
  Sonic Mode, title / attract, FBI screen, **PC Start-up Screens** (the 1998 PC's SEGA screen and zombie title art at
  start-up; off by default); **Advanced**: game speed, music numbering, Trailer Mode, the 4P
  boss hit points and enemy toughness, guards), **Mods** (each mod On / Off, its Settings page) and **System** (Language,
  Repair / Change Files (the setup window), Check for Updates, What's New, desktop shortcut, Add to Steam). Most tabs end with **Reset to Defaults** (it asks
  first). Long lists show a scroll bar. **Live Background** Off shows the attract's scenes as stills in turn.

**Boss Mode** (the PC port's): pick the Chariot, the Hangedman, the Hermit, the Magician or All Bosses (the four in a
row, the clock kept). It follows the 1998 PC's own Boss Mode: the game opens straight on the boss's title card (no
walk to the boss), the clock (minutes, seconds, hundredths) runs from the title card's end, stops on the boss's death
and in the pause; there are no continues and nobody joins during a fight. A new best time asks for your name on the
PC's own name-entry screen (a letter grid you can click, aim at or move with the pad, or type on the keyboard) and goes
into the best-times tables (High Scores: the page arrows reach the five boss tables after PC Mode's). Boss Mode runs on
the PC's maths too (the Chariot and Hangedman fights match a 1998 PC recording). Online too: see Online co-op.

**PC Mode** (the PC port's): each player first picks a character, as on the PC: Rogan, G, Rogan 2, G 2, Sophie or the
Researcher, each with its own hit points, rounds per magazine, bullet damage, reload time and hit size. With Players 3 or 4
(the 4-player mode) the screen shows four panels (P1 red, P2 blue, P3 green, P4 yellow): each player picks with their
own controls (the mouse, their keyboard keys: arrows left / right pick, fire or start = Ready, reload takes Ready back;
or their gamepad: d-pad / stick, South / Start = Ready, East takes it back), and the game starts when everyone who
plays is Ready (computer teammates get a random character). The game then follows the PC's rules (who gets the kill credit, the life gift, no shot flash, the PC's
auto reload, shots that pass scenery, the bleeding cap). **Continues** (Options, 0 to 9, default 5) is the PC's shared
credit pool: every start and continue takes one from it (players 3 / 4 too). PC Mode keeps its own ranking and never uses the Sonic Mode speeds.
PC Mode runs the 1998 PC's own maths and rules (the bosses, the camera, the creatures' bodies): Chapter 1 matches a
recording of the 1998 PC to the last frame. With the PC game folder set it also reads the PC's camera paths and motion
table from it. Online too: see Online co-op. Not done yet: the PC's own drawing of some effects, the characters'
bodies in the endings (see [docs/pcmode.md](../pcmode.md)).

**Gallery**: the game's models in 3D, in categories down the left: **Players, Humans, Creatures, Bosses, Items** (the
golden frog, the life item, the gold coin, props worth a look with their damage steps), **Cut Content** (creatures and a
Hermit head in the arcade data the game never uses; most have no textures there, so they are shown untextured) and
**Cut-scenes**. 65 entries, arcade or PC models, their motions; an info panel per entry (official name, where it
appears, hit points where the data says, a short line); backgrounds: dark (softly lit, a floor shadow), two rooms of
the game's world (the Chapter 1 bridge, a Chapter 2 mansion corridor), the game's own skies (Chapters 1, 2, 4), grey,
blue, white. It opens on Thomas Rogan (Players). The motion and the slow turn are off at first. Keys: Q / E entry, Tab /
Shift+Tab (or 1-6) category, drag or arrows turn, right / middle drag or Shift+arrows pan, wheel or + / - zoom, Space
play / hold the motion, M next motion, **T hide the page** (full screen; T / Esc back), I info panel, O slow turn, L
light, R / Home reset, S arcade / PC, B background, K layout, C cut-scenes, Esc back. **Blood** (the Gallery's own
settings, taken from Options and Mods each time it opens and never saved: the game keeps its own): G / Shift+G Blood
Color (Red, Green, Blue, Purple, Yellow, Custom with its red / green / blue; the arcade has no yellow, so its models
take the custom recolour in yellow), N Rainbow Blood (its Colors, Speed and Creature Blood on the Remake page), J
Blood Particles (a hit's blood burst on a part given a damage step, the drips from a cut part). **Damage** (the game's
own damage and part-loss models, from its tables: the models a shot part takes, the damage routines that cut off the
head and arms, the head's blow-off step): per body part (Head, Right Arm, Left Arm, Body, Legs) Whole, Damage 1, 2 ...
and Off where the game can shoot it away; Z the part, X its next state (Shift+X back), Shift+Z all whole. A body step
the game ties to a part loss takes those parts with it (the zombies' last chest damage: the head and both arms).
Entries without damage models (the players, the people, the bosses, Baba) say so. Pad: LB / RB entry, L3 category,
right stick turn, left stick pan, LT / RT zoom, X play / hold, Y next motion, View background, Start hide the page,
R3 reset, B back. In the **Remake menu style** the Gallery is laid out like the Resident Evil 2 / 3 / 4 remakes'
galleries (layout and feel only, drawn by this project): the model large on a dark, softly lit stage with a faint floor
reflection, the categories and the entries' list in a slim column on the left, the entry's "file" on the right (the
name in large caps, a red rule, its category, the description, Appears / Type / Hit points rows, the boss's
weak-point card, the settings in three panels, H or a click on their names between them: **Viewer** (Motion, Model,
Light, Background, Layout), **Blood** (Blood Color, Custom Red / Green / Blue, Rainbow Blood, Rainbow Colors, Rainbow
Speed, Creature Blood, Blood Particles) and **Damage** (each body part's state, All Parts) - click a row to change it), the
controls as key caps along the bottom (click Light, Play, Next Motion, Hide UI, Background, Back). A new entry
fades and slides in. Its Cut-scenes page uses the same look. **Layout** (K): in the Remake style Remake (default) ->
portraits -> the Classic page; in the Classic style Classic (default) or **portraits** (after The House of the Dead: Remake's gallery: a grid
of portraits on the left, the name in red, the description, the boss's weak-point card and the controls on the right;
Q / E category, W A S D or d-pad move in the grid, Tab more text). **Cut-scenes** (the last category, or key C): the players' cut-scenes
(15, by chapter), played by the game's own scene code with 1-4 players and arcade or PC models. Play runs the game
ahead to the scene without picture or sound (under a second), then shows it; Replay starts at
once. Watching: Space pause, R replay, S slow motion (half speed), F **Free Cam** (W A S D Q E move, right-drag look,
the wheel zooms), C Clean View, T subtitles, A **Actors**, Esc back (pad: A / Cross pause, X replay, Y slow, L3 Free Cam,
R1 Clean View, d-pad down subtitles, L1 Actors, B back; left click pauses, right click replays). **Actors** (also rows
on the Cut-scenes page): who plays Rogan's, G's, Player 3's and Player 4's part: Rogan, G, Player 3, Player 4, Sophie,
the ten researchers, Dr. Curien, zombie Sophie (picks kept in launcher.ini). Command line: `--scene-view 2:12`
(chapter:scene; with `--players`, `--models`).

**Cut-scenes in play**: hold the trigger / fire / start (or a pad's fire button) for 3 seconds to skip one: a ring
fills in the bottom bar. Esc / P / a pad's Start pauses a cut-scene. Both offline only (online, the host's trigger skips
where the arcade allows).

**Record-friendly (clips of the cut-scenes):** "Clean View" on the Cut-scenes page (On by default; key C, also while
watching) shows only the picture: no HUD, lamps, prompts, crosshairs or mouse cursor. The keys' line shows small at
the bottom for 2 s, then fades; any key brings it back for a moment. The end shows nothing until you press a key (then
"Over. R replay  Esc back"). The scene's music starts with it (the fast-forward is silent). For a clip:
`hotd --scene-view 2:12 --players 4 --models arcade` (or `--models pc`), in borderless fullscreen (the default; F11 /
Alt+Enter toggles). Start recording, press R to play it from the start, stop after it ends; Space pauses on a frame.
"Subtitles: On / Off" next to it (key T while watching) hides the cut-scenes' captions; Clean View On + Subtitles Off
is only the picture (command line: `--scene-no-subtitles`).

**Trailer Mode (recording gameplay):** Options > Gameplay > Advanced > Trailer Mode, or **F7** in the game (a 1 s note
says On / Off; F7 lasts for that run only, Options keeps it). While on, the game shows only the picture: no lamps,
score, ammo, prompts, players 3 / 4's bands, online info, crosshairs, mouse cursor or subtitles. You still aim and
shoot as usual (the game plays the same; only the drawing changes). Off by default. Command line: `--trailer`.

**Photo Mode:** **F8** in any game (Arcade, PC Mode, Boss Mode, Survival, The Typing of the Dead 0 ...), or **Photo
Mode** in the pause menu. The game stops completely (nothing moves, no timer runs, the music and sounds are held where
they are) and a free camera starts where the game's camera is. Keys: W A S D / arrows move, Q / E down / up, Shift
faster, Ctrl slower, hold a mouse button and drag to look, the wheel or + / - change the field of view (0 or the middle
button resets it), R puts the camera back, C slow camera, **H hides the HUD** (and the help line at the top), **F12**
(or Enter) saves a full-size screenshot to `screenshots\`; F8 / Esc / Backspace leave it (from the pause menu: back to
the pause). Pad: sticks move / look, LB / RB or the triggers down / up, d-pad up / down field of view, R3 resets it, X
(Square) puts the camera back, Y (Triangle) hides the HUD, A (Cross) screenshot, B (Circle) / Start leave, L3 faster,
Back slow camera. On leaving, the game goes on exactly where it stopped (nothing in it changed). Offline only: in an
online game the pause shows it greyed ("offline only") and F8 says why. Not in VR. Inspired by Tenome's Typing of the
Dead EX community patch (idea only). Test run: `--photo-test F:N` (with `--frames`; add `--render --shot-dir <dir>`
for pictures).

**Jukebox** (main menu, under Gallery): listen to anything the game plays. Three lists: **Music** (each song named by
where the game plays it: Title and attract, Chapter 1-4, Boss: Chariot / Hanged Man / Hermit, Boss: Magician, Game over,
Chapter clear, Ending and credits, Name entry, Menu), **Sound Effects** and **Voices**. **Sound** (top right, or Tab)
switches the source: **Arcade** sends the game's own sound commands to the arcade sound board (your ROM set's sound
program and samples), **PC** plays the 1998 PC release's music files (Music\TrackNN; the info line also gives the
Saturn disc's number) and its sound files. Play, Stop, Prev / Next, Play once / Loop one / Loop all / Shuffle, the
game's Music and Effects volumes (- / +, saved as in Options), a time and a progress bar where the length is known
(the PC's music: click the bar to jump). The menu music stops while you are on the page and comes back on Exit.
Keys: Up / Down choose, Left / Right the list, Enter play, Space play / stop, S stop, N / P next / previous, L the mode,
Tab the source, + / - volume, Page Up / Down, the mouse wheel; pad: d-pad, South play, West stop, North the mode,
shoulders previous / next, a stick click the source, East back.

The line at the bottom explains the item under the hand. Mouse, keyboard (the arrows move the hand, Enter / Space
click, Esc back), a gamepad (d-pad / stick, South / Start, East / Back) and a light gun's pointer all work. The whole
640 x 480 picture always fits the window (side or top / bottom bars). Every setting is still in `launcher.ini` and the
setup window (Options -> System -> Repair / Change Files) picks the game files.

### Secrets

The 1998 PC version's hidden codes work here too (found with a tip from RUNESA, thank you). On the menu, hold **Ctrl** and type **SKIDMARX**: Cheat and Edit
Char Stats appear under Quit (Cheat: start at any stage and scene, Free-Play); in play, with the code on, **Ctrl + 1 /
Ctrl + 2** give player 1 / 2 infinite ammo and lives. Then hold **Ctrl** and type **CREATURE**: Creature Test appears
too (the PC's creature list; View in Gallery shows it in 3D). Type a code again to switch it off; nothing is saved. Details:
[docs/teaser_status/pc_cheats.md](../teaser_status/pc_cheats.md).

**The arcade's score display** (Model 2, tip also by RUNESA): at the title screen (Title / Attract on), pull the
**left gun's trigger 3 times**, then the **right gun's twice** (player 1 / player 2: the mouse and player 2's trigger
key work too), then press Start. In play a **SCORE:00000** line shows each player's score at the top, as on the
cabinet. The title also knows the cabinet's other trigger codes (LLRLL, RRLRR, LRLRLR, LRLLRR, RLRRLL, LRRLLR: they
swap the players' bodies in the cut-scenes). Without the code: Options -> Gameplay -> **Score Display** (offline
games). Found in the arcade program (title_code_screen 0xD2C0) and checked in MAME
([docs/decompilation.md](../decompilation.md), "Title trigger codes").

Thanks to **RUNESA** for both tips (YouTube comments, 2026-10-20 and 2026-10-26).

## Crosshairs

Options -> Video -> **Crosshairs** opens the **Firing Range**: pick the Player (P1-P4), then their **Crosshair** (arcade
style, the PC's, simple cross, ring + dot, corner brackets, gap cross, capped cross, all drawn by the game, then your own pictures),
**Color**, **Size** and **Thickness**; Copy to Every Player; Teammate Crosshair Flashes; Reset to Defaults. The range
below has targets every player can shoot with their own mouse / gun / pad (Tab: the keyboard players aim with their
keys; Tab / Esc gives the keys back). Each player's choice is their crosshair in the game (`launcher.ini`:
`crosshair=0..10`, `crosssize=0..4`, `crossthick=0..3`, `crosscolour=`, the same ending in 2 / 3 / 4 for the others; command line `--crosshair auto|arcade|pc|cross|ring|brackets|gap|capped|custom:<name>`,
`--crosshair-size tiny..huge`, `--crosshair-thickness thin..bold`).

Your own: put PNGs in `data\crosshairs` (or `crosshairs` in the settings folder), directly or one sub-folder per sight (the
folder name is the choice: "Custom: name"): `crosshair.png` is tinted per player (draw it white or grey; 1P red, 2P blue),
or `p1.png` / `p2.png` are used as they are (only `p1.png`: both players). Any other `.png` directly in the folder is a
tinted choice named after the file. The Firing Range's **Crosshair** row's help line names the settings folder's one (made at
its first visit). Transparent, not interlaced, up to 1024 x 1024; the picture's middle is the aim, one
picture pixel = one screen pixel at 1080 lines (scaled with the window and the size setting).

## CRT filter

Options -> Video -> **CRT Filter**: Off (default), Arcade Monitor (the cabinet's 24 kHz monitor: 384 lines, aperture
grille, slight curve), Consumer TV, Sharp Scanlines, Custom (**CRT Settings**: scanlines, mask strength / type, curvature,
bloom, brightness; crosshairs crisp over the filter (default) or in it; F12 screenshots filtered or plain). The scanlines
follow the game's own lines (arcade 384, PC 480) at any window size; aiming goes through the curvature. `launcher.ini`
`crt=off|arcade|tv|sharp|custom`, `crt.scan= crt.mask= crt.masktype= crt.curve= crt.bloom= crt.bright=`; `--crt <preset>`.

## Gamma

Options -> Video -> **Game Gamma** and **Menu Gamma**: 0.60 - 2.00 in 0.05 steps (a bar: drag it, or Left / Right), 1.00 (default) = the
picture as before. Above 1 the dark and middle tones get brighter while black stays black and white stays white (a
gamma curve, not a brightness lift), for players who find the game too dark (the cabinets were brighter than MAME's
picture: docs/formats.md, "Why the picture is darker than the cabinets"). It applies to the whole picture: arcade and
PC models, the HUD, VR, F12 screenshots and `--render`. Game Gamma is the play; Menu Gamma the menus, the Gallery and
the other screens outside the play (so Menu Gamma changes while you move its bar; Game Gamma shows in the game, and in
the pause menu's settings). `launcher.ini` `gamma=1.00` (Game Gamma, as before) and `menugamma=1.00`; `--gamma
<0.6-2.0>`, `--menu-gamma <0.6-2.0>`.

Options -> Video -> **Black Level** (arcade models): 64 (default, MAME's) down to 0 in steps of 4. The arcade picture goes
through MAME's monitor curve, which turns every value up to 64 black; Gamma cannot bring those shades back (it only
greys them). Lowering the Black Level moves that point inside the renderer, so the detail in dark areas comes back.
64 gives exactly the picture as before. `launcher.ini` `blacklevel=64`, `--black-level <0-64>`.

## Model Viewer

The release package also contains the ReWrithe Model Viewer (`Model Viewer.bat`, `bin\hotd_viewer.exe`): a free camera
through the four chapters' stages and their models, built from your own arcade ROM and PC files (it finds `data\arcade`
and `data\pc` by itself, as the game does). Controls are on screen (H hides them): WASD / Q / E move, hold the right
mouse button (or M) to look, 1-4 chapter, Tab arcade <-> PC, F1-F5 / P pick the source of a category or model, U / J
creature motions and animation, L / F / G lighting and filtering, X the arcade color rows (as in the game / the area's
own), Y rides the Chapter 1 camera rail, F12 saves a
screenshot to `screenshots\`, Esc quits. It starts fullscreen (F11 / Alt+Enter toggles; `--windowed` for a window).
