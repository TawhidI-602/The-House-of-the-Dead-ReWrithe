# Custom Survival arenas

[Modding Guide](../modding.md) > Maps

**What it changes.** Adds an arena to **Survival** (More Modes > Survival > **Custom** tab): a place on one of the game's own
stages, with your creature list and entrance points. The mod holds **no art, only numbers**: the stage, creatures and
music come from the player's own game files. **How the game uses it.** The game starts the story at your chapter / event,
runs the lead-in unseen up to the creature wait you name, and takes that place as the arena; the rounds, shop and
scoring are Survival's own. The four built-in arenas stay on their chapter pages (Survival > Chapter 1 / 2 / 3 / 4); the
tab lists the first 7 custom arenas. A custom arena's scores go in its own row of the Survival table, by its folder name.

## Where the files go

`mods\maps\<arena>\mod.ini` (the one file). Try the example: turn on **Example: One-Sided Platform**
(`mods\maps\example-arena\`, off until you do), then Survival > Custom; or `hotd --mod example-arena --survival example-arena`.

## mod.ini

```
[mod]
name = My Arena            ; shown on the Custom tab and in the game (not translated)
type = arena
default = off

[arena]
chapter = 3                ; 1-4: the stage
event = 1                  ; the story event the game starts at (its lead-in runs unseen up to the arena)
wait = 0                   ; the arena is the (wait + 1)-th creature wait of the lead-in
types = 28, 61, 62         ; creature types, weakest first (the early rounds take from the front)
takekind = 7               ; optional: count only the waits after a creature of this kind (-1: off, the default)
entrykind = -1             ; optional: the story's creatures of this kind come again, with their own entrance
entryshare = 0             ;   this many percent of the spawns (0-100)
view = ex, ey, ez, lx, ly, lz   ; optional: hold the camera at this eye looking at this point (default: the stage's own)
door = x, y, z             ; a place the creatures come from; as many lines as you like
door = x, y, z, viaX, viaZ, zLo, zHi   ; (a door with a lane, below: every door then needs one)
```

- **doors**: world x, floor y, z of each entrance. Put each on the room's floor, with a clear walk to the camera: the creatures
  walk straight lines to the player, ignoring walls and furniture. No door at all: the places the story's own creatures stood.
- **lanes** (the dining hall's table): a creature of a lane first walks to (viaX, viaZ), kept on the floor band zLo..zHi, and
  only from there straight to the player. That is how a built-in arena keeps them off the long table: there is no wall
  or box to put creatures out of; shape the walk with lanes.
- **types**: the creature type numbers of that chapter (docs/survival.md lists them; the default is Chapter 1's 11, 28, 24, 16).
- The rounds, the special rounds, the shop and the scoring are the game's own and the same in every arena. A custom arena's
  scores go in its own row of the Survival table, by its folder name.
## Tutorial: an arena with one entrance

Goal: add an arena to the Survival menu's Custom tab. A text editor is all you need.

1. **Start from the example**: copy the folder `mods\maps\example-arena` to `mods\maps\my-arena`.
2. **Edit `mod.ini`** (name, `types`, `door` lines). A small one:

   ```ini
   [mod]
   name = My Arena
   author = you
   type = arena

   [arena]
   chapter = 3
   event = 1
   wait = 0
   takekind = 7
   types = 28, 61, 62
   door = 425, -282, 678
   ```

3. **Start the game**: the new mod is On. More Modes > Survival > **Custom**: My Arena is there (with the scores in its own
   row, by the folder name).
4. **Check without the menu**: `bin\hotd.exe --mod my-arena --survival my-arena --mute --frames 6000` plays the arena; the
   self-test `--survival-test 2` ends with `SURVIVAL TEST: result=ok arena=my-arena round=2 ...`.
5. **Read `mods.log`**: under `[My Arena]  ON`: `changes:  a Survival arena (the Survival menu's Custom tab)`.

Finding good door coordinates for another stage: "Finding the coordinates" below.

## Finding the coordinates

Use a development build (`HOTD_UNRELEASED`; the release exe ignores these variables), and see docs/survival.md "Arenas":
`HOTD_SURVIVAL_LOGCAP=1` logs every spawn the lead-in captures (its place and the camera), `HOTD_SURVIVAL_WAIT=n` takes the
(n + 1)-th creature wait and logs each wait with the event and the camera (`survival: lead-in wait ...`),
`HOTD_SURVIVAL_START=c:e` starts at chapter c's event e, and `HOTD_SURVIVAL_DUMP=<file>` (with `--render`) writes the camera,
the spawn places and the stage's floors and walls near it. Pick doors on the floor of that dump, 100-130 units from the camera.

## Limits

- Ini only; the arena uses the stage's own creatures, models and music from your files. It cannot add new creatures, rounds
  or art.
- A mod that is wrong (no chapter / event, a door without a lane next to ones with, a number that is not one) is left out of
  the Custom tab with a line on the console naming the mod and the line.
- Online: every player needs the same arena mods on (the arena is sent by its place in the list).

## Troubleshooting

| Symptom | Meaning |
|---|---|
| The Custom tab says "No custom arenas" | No arena mod is On: Options > Mods. |
| The arena is not on the tab | The mod is left out with a console line naming the mod and the line (no chapter / event, a door without a lane next to ones with, a number that is not one). |
| Creatures walk through things | They walk straight lines to the player: move the doors to a clear walk, or use lanes. |
