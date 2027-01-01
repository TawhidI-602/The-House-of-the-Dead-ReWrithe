# Mod packs

[Modding Guide](../modding.md) > Mod packs

**What it is.** A pack is a collection of mods switched on and off as one row, with optional "choose one of these"
groups. It is the way to ship a themed set (characters + gun + sounds + HUD) as one download.

A **pack** is a collection of mods that is switched on and off as one (for example a "HOTD 2 in HOTD 1" pack with the
characters, the gun and its sounds, the HUD and the creatures). Drop a **pack folder** into `mods\packs\`; inside it uses
the same category folders as `mods\`:

```
mods\packs\hotd2-in-hotd1\
    pack.ini                optional: [pack] name, author, version, description, format = 1, default, order = <mod>, <mod>; [choice.<name>] groups
    models\players\         one mod = one folder (mod.ini optional, as everywhere)
    sounds\gun-sounds\
    textures\hud\
    gameplay\...            (a mod.ini needed, as in mods\gameplay)
```

- The pack is **one row** in Options > Mods (On when new, like any mod); its panel lists its **parts** (the members, by name), each of which can be
  switched off inside the pack. Switching the pack off switches every member off; a member you turned off stays off when you
  turn the pack on again.
- **Priority:** the pack has one place in the mod order (Move Up / Move Down on its page). Inside it the members follow in
  `order = ...` of `pack.ini`, else category by category (textures, models, sounds ...) by name. Where a member and a single
  mod change the same thing, the one higher in the whole order wins (`mods.log` says which).
- A member's id is `<pack>/<mod>` (`modsoff=` in `launcher.ini`; `--mod <pack>` turns the pack on with its members, a choice group's chosen option only).
  `mods.log` groups the members under the pack and names `pack > mod` in problems and in the crash report.
- Online co-op: a pack counts as its members: a `weapons\` member must be the same on every PC like any weapons mod.
- **Choices (switching between alternatives):** a `pack.ini` can group members so that exactly one of each group is on:

  ```
  [choice.players]
  label = Players
  options = hotd2-james-gary, hotd2-rogan-g, hotd2-kate
  default = hotd2-james-gary

  [choice.magician]
  label = Magician
  options = magician-remake, magician-hotd2
  default = magician-remake
  ```

  `options` are the members' folder names (or `<pack>/<mod>`), at least two. The pack's panel shows every group at the top as a
  setting (**Players:** `hotd2-james-gary`; a click picks the next option, the others of the group switch off). A member in no group
  stays a plain On / Off row. The choice is saved with the pack in `launcher.ini` (`modset.<pack>.choice.<name>=<option>`), is
  written to `mods.log`, and the chosen members count for the online must-match check like any mod. A group with fewer than
  two real options, or a mod in two groups, is not used and is said in `mods.log`.
  - **`none`** as an option means no member of the group is on: the game's own (for example HOTD1's own boss model); it can be
    the default (`default = none`) and may be in several groups. `--mod-set <pack>.choice.<name>=none` picks it.
  - **`labels = ...`** (optional): the name shown for each option, in the order of `options` (else the member's mod name; `none`
    shows "Off"). The group's `label` and these names go through the language files, so use words the game's `languages\*.txt`
    have (or add them there), for example:

  ```
  [choice.hermit]
  label = The Hermit
  options = hermit-recap, hermit-rig, none
  labels = HOTD2 Recap Model, HOTD2 Recap Rig, HOTD1 Model
  default = hermit-recap
  ```
- **Using the game's own mods** (`[uses]`): a pack can switch on the game's built-in gameplay mods (HOTD2 Effects, Big Head,
  Rainbow Blood, Ragdoll, the Hermit Fly Head) and set their settings while the pack is on:

  ```ini
  [uses]
  hotd2-effects = on              ; the mod's folder name = on | off
  hotd2-effects.sink = on         ; <mod>.<setting key> = one of the setting's choices (mod.ini [settings])
  hotd2-effects.poolsize = Large
  ```

  Each mod named there is a **part** of the pack on its panel (with its friendly name, an On / Off switch). Turning the pack
  off gives the player's own switches and settings back (nothing is written over them); switching a part off inside the
  pack leaves that mod as the player set it. When two On packs set the same thing, the higher one on the list wins. A line
  naming a mod or setting that does not exist, or a value that is not one of the setting's choices, is left out and said in
  `mods.log` (`pack.ini [uses] ...`); the log lists the pack's `uses:` lines.
- **Boss Mode's players** (`[pack] boss_players = <character>, <character>`): the names of the pack's own `[character]`s that
  play as players 1, 2 ... in Boss Mode when the player picked nobody (Character Select's picks win).
- **Compatibility**: `pack.ini` `[pack]` takes the same `game =`, `requires =`, `conflicts =` and `load_after =` keys as a
  `mod.ini` ([mod.ini](mod-ini.md) "Compatibility"); a member's own `mod.ini` may have them too. A pack's members never
  conflict with each other.
- **A picture**: a `preview.png` in the pack's folder (or a mod's) is shown on its panel on the Mods page (16:9 looks best,
  for example 320 x 180).
- Folders only (a zip of a pack is not read: unzip it into `mods\packs\`).
- `--mod <pack>` on the command line follows the choices too (the saved choice, else the default); `--mod-set
  <pack>.choice.<name>=<option>` picks another option for that run (as the Mods page does).

## The pack's page

Options > Mods > the pack > **Pack Options** opens the pack's own page: its parts at the left (each **On**, **Off** or
**Custom**), the chosen part's switches and models at the right with a live preview, **Pack: Off / On**, **Reset Pack**
and **Back**. Changes are saved at once and take effect from the next game. Without anything more in `pack.ini` the page
has a line for the choices ("Models"), one for the blood, and one for each other part. `[part.<name>]` sections group
them, in file order (whatever they leave out follows):

```ini
[part.bosses]
label = Bosses
about = Which model each boss uses.
choices = magician, hangedman      ; [choice.<name>] groups
members = samson-recap             ; mods of the pack (or a game mod it [uses])
preview = t76                      ; the Gallery entry shown (its key)
preview.hangedman = t50            ; shown when that row was the last picked
```

`blood = yes` puts the two blood rows on that line.

**The example picture** is the row's under the pointer (or the one picked last), else the part's `preview`, and shows the
option as chosen, before anything is applied (the page's changes are saved at once and applied when the page is left).
A row without a `preview.<choice or member>` line gets one by itself: the part's `preview` for the part's first member,
else the member's own rig or models (the game's own ones while it is Off), else, for a member of pictures only, one of
them while it is On. Sounds, music and scripts have none.

## Chapter cards

A member with a `cards\` folder replaces the game's chapter title card with its own moving pictures, while that card is
up: black over the window, the pictures drawn over it, in the game's own card time (180 frames; a skip after 60) with the
game's sounds. Visual only. The highest On mod's cards are used; a chapter with no card keeps the game's own, and so does
the Spanish PC version's card.

`cards\cards.ini`:

```ini
[cards]
screen = 640, 480                 ; the screen the numbers are in, fitted to the window

[chapter.1]                       ; [chapter.1.japan] too, for the Japanese game text (else this one)
T = title.png, 0, 0               ; a layer: its picture, and how far this chapter moves it

[motion]                          ; layer = from, to, x, y, sx, sy, opacity, x, y, sx, sy, opacity
T = 0, 30, 320, 240, 3, 3, 1, 320, 240, 1, 1, 1      ; frames 0..30: from three times its size down to it
T = 31, 179, 320, 240, 1, 1, 1, 320, 240, 1, 1, 0    ; then fading out
```

x, y are the picture's centre, sx / sy its size (1: as made). Between `from` and `to` every number moves evenly. A layer
may have any number of lines; all that hold a frame are drawn, in the file's order.

## Blood colors

A pack may offer its own blood colors: **Creature Blood** (the splashes, wounds and pools) and **Player Blood** (the
marks on the screen), picked independently on the pack's page.

```ini
[blood.creature]
default = #00FF00
optional = #FF0000
labels = HOTD2 Default, HOTD2 Optional   ; the shown names (else Default, Optional)
start = default                          ; a fresh pack: default | optional | custom

[blood.player]
default = #CC7711
optional = #660000
```

- **Custom**: color squares, Hue / Saturation / Brightness, and Rainbow. The shading of every picture stays.
- Player Blood colors the HUD mod's hit marks (`recolor = blood` pieces) and the game's own. A mark's color is its
  typical tone; lighter and darker pixels keep their ratio. A HUD mod may give a choice its own pictures in
  `hud\blood-default\` or `hud\blood-optional\` (the same file names), drawn as they are.
- 3 or 4 players: player 1 has the picked color, players 2 to 4 blue, green and yellow.
- A player who had set Options > Blood Color to something other than Red keeps it until picking here. The Rainbow Blood
  mod, while on, replaces both.
- A body may keep its own default: `blood = red` in its member's `[mod]` or its `[character]` section
  ([mod-ini.md](mod-ini.md)). It counts while Creature Blood is on the pack's Default.
- A pack that is off changes nothing.

## Tutorial: a pack with a choice

Goal: one pack row with two HUD colors to choose from and a new handgun sound.

1. **Make the pack folder** `mods\packs\my-pack\` with the member mods inside, in category folders:

   ```
   mods\packs\my-pack\pack.ini
   mods\packs\my-pack\hud\hud-green\hud\hud.ini        [s010] tint = #6BFF8C
   mods\packs\my-pack\hud\hud-blue\hud\hud.ini         [s010] tint = #6B8CFF
   mods\packs\my-pack\sounds\pack-sounds\sounds\cue30.wav
   ```

2. **Write `pack.ini`**:

   ```ini
   [pack]
   name = My Pack
   author = you
   description = A green or a blue HUD, and a new handgun sound

   [choice.hud]
   label = HUD color
   options = hud-green, hud-blue
   default = hud-green
   ```

3. **Start the game**: **My Pack** is one On row; its panel lists the parts and, at the top, **HUD color: hud-green**.
   A click picks the next option (hud-blue) and switches the other off. Switching the pack Off switches every member off.
4. **Read `mods.log`**: the pack block lists `members:  my-pack/pack-sounds, my-pack/hud-blue, my-pack/hud-green` and
   `choice:   HUD color: hud-green (default)  [options: hud-green, hud-blue]`; each member follows as `[My Pack > pack-sounds]`.
5. Share the pack as a zip of the `my-pack` folder for players to unzip into `mods\packs\`.

## Troubleshooting

| `mods.log` says | Meaning |
|---|---|
| `a file straight in packs\ (a pack is a folder): ignored` | A zip or loose file in `mods\packs\`: unzip it, packs are folders. |
| `not a category folder of a pack (...): ignored` | A folder inside the pack that is not textures, models, sounds, music, weapons, hud, maps, characters or gameplay. |
| `pack.ini [choice.<name>]: option X is not a mod of this pack (left out)` | An `options =` name that is not a member's folder name. |
| `pack.ini line N: ... not a key this game version knows` | A misspelled key in `pack.ini`. |
| `pack.ini [uses] x: no such mod (left out)` | `[uses]` names a mod folder that is not there (the game's own: `hotd2-effects`, `big-head`, `rainbow-blood`, `ragdoll`, `hermit-head`). |
| `pack.ini [uses] x.y = z: not one of the setting's choices` / `no such setting of that mod` | Check the mod's `mod.ini` `[settings]` for the key and its choices. |
