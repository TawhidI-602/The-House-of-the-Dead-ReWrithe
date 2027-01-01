# The mods folder, load order and the Mods page

[Modding Guide](../modding.md) > The mods folder

**What it is.** Every mod is a folder inside a category folder of `mods\`. The game scans these folders at the start,
shows each mod on **Options > Mods**, and lets the enabled ones replace or add files by ID. This page is the map of
the folder, how names and priorities work and what the Mods page does. Each kind of mod has its own page (the table in
the [Modding Guide](../modding.md)).

`mods\` sits in the game's folder (the portable root, next to `bin\`). **Players drag and drop here, no menu needed.**

```
mods\
    textures\      texture packs                (PNGs named by texture ID)
    models\        model packs                  (OBJ, glTF, GLB)
    sounds\        sound mods                   (WAV, OGG)
    music\         music mods                   (OGG, MP3, WAV)
    weapons\       weapon mods                  (weapons.ini and their sounds)
    maps\          custom Survival arenas       (a mod.ini with an [arena] section)
    characters\    Character Creator characters   (.ini files)
    gameplay\      the game's own code mods     (Ragdoll, Big Head ...; need a mod.ini)
    packs\         mod packs: folders with these category folders inside ("Mod packs" below)
    README.txt
```

A mod is **a folder inside a category folder**. The category tells the game what the mod is, so **`mod.ini` is optional**:
with none, the folder's name is the mod's name and the type comes from the category (textures, models, sounds, music and
weapons: a content pack, which picks up whatever is in its `textures\`, `models\`, `sounds\`, `music\`, `weapons\`; maps: an
arena; characters: a character mod). `gameplay\` mods need a `mod.ini` (`type = ...`). A `mod.ini` that is there always wins
over the category. The category folders are only a place to sort mods: a sound mod in `textures\` still works if its `mod.ini`
says what it is.

**A new mod is On at the next start.** The game remembers what you switched off in `launcher.ini` (`modsoff=`), so a mod you
turned Off stays Off. A mod's `mod.ini` may say `default = off` (the shipped examples do): it is then Off until you switch it On.

Languages are not mods: they go in the `languages\` folder (docs/translating.md).

### The old places still work

The game also reads `data\mods\<mod>\` (older installs; the same layout as before) and `mods\<mod>\` in the settings folder (next
to `launcher.ini`), and a folder you name with `--mods-dir <folder>` (one folder per mod, no categories).

### Same name: who wins

The folder's name is the mod's ID (what `launcher.ini` and `--mod` use). When two mods have the same ID, the one found first is
used and the other is ignored. The order is: `--mods-dir`, then `mods\` (the package's, then the checkout's), then `data\mods\`,
then the settings folder's `mods\`. Inside `mods\` one name can be used once over all category folders (a mod of the same name in
`sounds\` and in `music\`: the first category folder in the list above wins). When two **different** mods change the same texture,
model or sound, the higher one on the Options > Mods list wins (mods.log says which).

## Folder layout (one layout for everything)

A mod is a folder; the game picks files up **by where they are and what they are called**. Every folder is optional.

```
mods\sounds\my-mod\
    mod.ini                 the manifest (below; optional in a category folder)
    textures\               PNGs named <anything>_<texture ID>.png         (textures page)
    models\                 <anything>_o<object ID hex>.obj | .gltf | .glb  (+ .mtl, .bin, PNGs); mod.ini [model] for more control
    sounds\                 cue<N>[_label].wav | .ogg                      one PC cue's sound ("Sounds and music" below)
                            code_<hex>[_label].wav | .ogg                  one arcade sound code (wins over its cue)
    music\                  track<NN>[_label].ogg | .mp3 | .wav            CD track NN (the arcade board's songs too)
    weapons\                weapons.ini, <weapon>_fire.wav, <weapon>_reload.wav   Survival / Horde (docs/weapons.md)
    hud\                    hud.ini, <label>_<id>.png                      HUD pieces; in the game folder: mods\hud\<mod>\ ("Custom HUDs")
    subtitles\              <language code>.txt                            (docs/subtitles.md)
    lang\                   (a language's own pictures: docs/translating.md)
```

## The Mods page

Options > **Mods** (the Mods tab of both menu styles, the Remake and the Classic 1998 PC look) is a **list and a panel**, like a
mod manager's:

- **The list** (left): **Open Mods Folder** and **Open Mods Log** at the top, then one line per mod: its **check** (On / Off),
  its name, a small **tag** of what it is (Pack, Textures, Models, Sounds, Music, HUD, Weapons, Gameplay, Map, Character ...) and a
  red **flag** when something needs a look: `!` (a problem in `mods.log`), **Conflicts: N** (it and other mods change the same
  things), **Held off** (it conflicts with a mod above it: [mod.ini](mod-ini.md) "Compatibility"), **Too new** (it needs a
  newer game). A pack is one line.
- **The panel** (right) shows the **selected** mod: its picture (`preview.png` in its folder, 16:9 looks best; none: the game's
  logo), name, author and version, what it changes, its description and its warnings (problems, conflicts, a missing mod:
  **Needs X**, **Overrides X (12 shared)** / **Overridden by X (3 shared)**). Under them its controls, short and in this order:
  what the warnings offer (**Turn On X**, **Use With X**, **Move Above X** / **Move Below X**), a pack's choices, the mod's
  settings (a click or Left / Right steps the value), a pack's **Parts** (each member and each of the game's own mods the
  pack uses, by name, with its own switch; a click on **Parts** folds the list), its **priority** (**Move Up** | **Move
  Down**, with a line saying where it is: the higher mod wins where two change the same thing) and **Defaults**.
- **Mouse / light gun**: click a mod's line to select it, its check to switch it. **Keyboard / pad (Remake style)**: Up / Down
  move through the list and the panel follows; Enter / A switches the mod On / Off; Right goes into its panel (Up / Down there,
  Left / Right step a value), Left on a button or Back returns to the list; Q / E (LB / RB) change the tab. **Classic style**:
  the keys move the hand, Enter clicks, as on every Classic page; the wheel scrolls the column under the hand.
- Everything is saved in `launcher.ini` (`mods=` the On mods in order, `modsoff=` the Off ones, `modset.` the
  settings). Mods are per PC: nothing is sent online (a weapons mod says **Same files on every PC**: the online check compares those).

Command line: `--mod <mod>` (repeatable) uses only those mods for this run (`--mod ragdoll`); `--mod-set
<mod>.<key>=<value>` sets one setting for this run (`--mod-set ragdoll.friction=Rough`); `--no-mods` uses none.

## Tutorial: drop a mod in, order it, switch it off

1. **Open the folder**: Options > Mods > **Open Mods Folder** (the game's `mods\`, made with its category folders when missing).
2. **Drop a mod**: put the folder (for example one you downloaded and unzipped) into the category folder it belongs to:
   `mods\sounds\my-sounds\`. If you do not know the category, read the mod's own readme; a `mod.ini` that says `type = ...`
   works in any category folder.
3. **Start the game**: a mod found for the first time is **On**. Options > Mods lists it; its check switches it On / Off.
4. **Order it**: when two mods change the same thing, the higher one wins. Select the mod: its panel has **Move Up / Move Down** (and, when it shares things with another mod, **Move Above X** / **Move Below X**).
   `mods.log` names the winner as `CONFLICT: texture p0520: broken-mod wins (priority), my-textures is not used for it`.
5. **Try one mod alone** from the command line: `bin\hotd.exe --mod my-sounds` (only that mod for this run);
   `--no-mods` is the original game, byte for byte.
6. **Read `mods.log`**: every mod, its folder and what it changes. `[my-sounds]  ON` with
   `changes:  sound cue30  <- cue30_handgun.wav` means the game found and read your file.

## Troubleshooting

| Symptom | Cause and fix |
|---|---|
| The mod is not on the Mods page | It is a loose file, not a folder, or sits in the wrong place: `mods.log` says `a file straight in the mods folder` or `a file straight in a category folder`. Put the folder inside `mods\<category>\`. |
| A category folder is ignored | `not a mods category ... and no mod.ini: skipped`: use one of textures, models, sounds, music, weapons, hud, maps, characters, gameplay, packs (or add a `mod.ini` that says what it is). |
| The mod is there but changes nothing | It is Off (Options > Mods), or a higher mod wins the same ID (`mods.log` says which), or its files are in a folder the game does not read: `not something this game version uses`. |
| A file is listed as `not a file this folder uses` | The file name or extension does not match the rule of that folder (each kind's page lists them). |

## Checking a mod without playing

Every tutorial can be checked from a command prompt in the game folder, with no window and no sound:

```
bin\hotd.exe --mod my-textures --render --size 1280x720 --autofire --lives-kept 1 --chapter 1 --default-route ^
  --frames 960 --shot-at 900 --shot-dir C:\work\shots --mute
```

`--shot-at 900` writes `C:\work\shots\render_f900.png` of the 900th frame (add `--models pc` for the PC models, `--no-mods` for the
same picture without any mod). `--frames 3` alone is enough to write `mods.log`. The first lines on the console say what was
read: `[mods] 41 mod(s) found, active: my-textures`, `mods: audio: 1 sound(s) by cue, 0 by code, 1 song(s)`.
