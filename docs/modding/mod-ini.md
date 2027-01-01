# mod.ini reference

[Modding Guide](../modding.md) > mod.ini

**What it is.** The manifest in a mod's folder: its name, author, description, kind, default state, settings and
(for model, rig, arena and character mods) the entries that say what it replaces. It is optional in a category folder:
without one, the folder's name is the mod's name and the category says what it is.

A plain text file (UTF-8). `;` or `#` starts a comment line. Every line is optional.

```ini
[mod]
name = My Mod                 ; the name in the Mods list (up to ~22 letters show)
author = you
version = 1
description = One line: what it does (the help line under the list)
type = textures               ; textures (a texture pack: the default), models (a model pack), or a built-in mod: ragdoll, rainbowblood, bighead
default = on                  ; on / off: whether a new mod starts switched on (until the player switches it)
models = both                 ; texture packs: arcade / pc / both, the model source the pictures are for
depth = auto                  ; auto / sort / buffer: how this mod's models and pictures hide each other (below)

[settings]
; key = label | default | choice, choice, ... | help line
strength = Strength | Normal | Low, Normal, High | How strong it is

[recolour]
; texture packs: colour rules (textures page, "Recolour rules")
blood = #30C040
```

A `;` after a value (with a space before it) starts a comment too.

| Key | Meaning |
|---|---|
| `name`, `author`, `version` | Shown in the Mods list and its help line |
| `blood` | `red` or `#RRGGBB`: what the bodies this mod replaces (`[rig]` / `[model]`) bleed while the blood color is at its default: painted wounds, sprays and pools. A color the player picks, or Rainbow Blood, wins. In a `[character]` section: that character's own |
| `description` | The help line when the mod's row is lit |
| `type` | `textures`: a content pack (pictures, models, colour rules, sounds, music, weapons: the folders it holds say what it changes; the Mods page lists them). `models`, `sounds`, `music`, `weapons`, `pack`: the same kind under another name (a model pack has its `[model]` sections: "Model packs" below). `splash`: your own start-up picture ("Splash screens" below). `character`: Character Creator characters ("Characters" below). `ragdoll`, `rainbowblood`, `bighead`, `hermithead`: the built-in Ragdoll, Rainbow Blood, Big Head and Hermit Fly Head Mods (their code is in the game; the folder gives them their texts and settings) |
| `default` | `off`: the mod starts switched off (good for a mod that changes a lot). Default `on` |
| `models` | Texture packs: which model source the pictures are for |
| `depth` | How the models this mod draws hide each other and the rest. `auto` (default): your custom models (OBJ) per pixel, models that only get your pictures as the game draws them (Arcade Sort). `sort`: the arcade's polygon sort (whole polygons in order; good for flat, layered arcade-style art). `buffer`: a per-pixel depth buffer (good for new, detailed shapes that cross other polygons). Only the models your mod changes are affected |
| `[settings]` | The mod's own settings, shown on its **Settings** page (below) |

### Settings

Each line of `[settings]` is one setting: `key = label | default | choices | help`.

- `key`: a short name (letters, digits, `_`). The value chosen is saved per PC in `launcher.ini` as
  `modset.<mod>.<key>=<value>`.
- `label`: the row's name on the mod's Settings page.
- `default`: one of the choices (the first one if it is not in the list).
- `choices`: the values, comma-separated, in order. Left / Right (or a click) steps through them; the Remake menu style
  also opens them as a list.
- `help`: the help line.

A texture pack has no code to read settings today, so settings matter for the built-in mods (Ragdoll). They are kept
here so a mod's settings page needs no programming once more built-in mod types arrive.

## Format versions

`mod.ini` may say `format = 1` under `[mod]` (a missing line is 1). A future version of the game may add things to `mod.ini`
or new categories; an older game then reads what it knows, **skips the rest and says so in `mods.log`**
(`this game version reads format 1`), and an old mod keeps working in a newer game.

## Compatibility

Four optional `[mod]` keys (also in a pack's `pack.ini` `[pack]`) say what a mod needs and what it does not get along with:

| Key | Meaning |
|---|---|
| `game = 1.5.0` | The oldest game version the mod works with. An older game keeps the mod **off** (it is not loaded), marks it "Too new" on the Mods page and says why in `mods.log` (`game = 1.6.0: needs game version 1.6.0 or newer (this is 1.5.0): the mod is not loaded`). |
| `requires = base-pack, my-sounds` | Mods it needs (their folder names; a pack's member as `<pack>/<mod>`). One that is missing or off is said on the mod's panel (**Needs ...**) with a **Turn On** button, and in `mods.log` (`rules: requires ...`). The mod still loads. |
| `conflicts = other-mod` | Mods it must not be used with. When both are On, the **lower one on the list is held off** (its panel says **Held off: conflicts with ...**) until you press **Use Both** on its panel. Either mod may name the other. |
| `load_after = base-pack` | When you turn this mod on, it is placed **above** those mods on the list, so it wins where both change the same thing (it is loaded after them). |

A pack's own members never conflict with each other; a member and an outside mod follow the same rules as any two mods.
None of this changes online play: the online check still compares the mods that end up On.

## Depth (advanced)

The arcade board has no depth buffer: it sorts whole polygons. The game draws the arcade models the same way
(**Arcade Sort**), which is what the arcade shows; a per-pixel depth buffer only adds small glitches there (clothes or a
door showing through), so there is no menu row for it. PC models always use a depth buffer, and so does the cut-scene
viewer's Free Cam. For testing, the whole game can still be switched: `drawdepth=sort` / `drawdepth=buffer` in
launcher.ini, or `--draw-depth sort|buffer` on the command line (default `sort`).

A mod's own items follow its `depth =` instead, whatever that setting says (not in the Free Cam: per pixel there). A
"buffer" item drawn among Arcade Sort models takes its depth from its own shape, in the same order as the arcade
polygons around it; a "sort" item among Depth Buffer models takes its polygons' arcade sort keys whole. Custom models have
no arcade sort keys, so `sort` makes no difference to them: their depth always comes from their shape.

## Other sections

| Section | Used by | Page |
|---|---|---|
| `[recolour]` | texture packs | [textures](textures.md) |
| `[model]` | model packs, the back prop | [models](models.md), [totd-prop](totd-prop.md) |
| `[rig]` | rig swaps | [rigged characters](../rigged_characters.md) |
| `[arena]` | custom Survival arenas | [maps](maps.md) |
| `[character]` (in the `.ini` files) | Character Creator characters | [characters](characters.md) |
| `[settings]` | built-in mods | [built-in mods](ragdoll.md) |
| `hud\hud.ini`, `weapons\weapons.ini`, `pack.ini` | HUD, weapon mods, packs | [hud](hud.md), [weapon-mods](weapon-mods.md), [packs](packs.md) |

## Tutorial: give a mod a name

1. Take the five-minute mod of the [Modding Guide](../modding.md) (`mods\hud\my-first-mod\hud\hud.ini`). Without a `mod.ini`
   the Mods page shows the folder's name.
2. **Add `mods\hud\my-first-mod\mod.ini`**:

   ```ini
   [mod]
   name = My First Mod
   author = you
   version = 1
   description = Green bullets (my first mod)
   ```

3. **Start the game**: the row now says **My First Mod** and its help line is the description. Add `default = off` to ship the
   mod switched off (the player turns it On).
4. **Read `mods.log`**: `[My First Mod]  ON`, `format:   1`, `author:   you   version: 1`. A misspelled key is a `PROBLEM:` line
   with the line number (`mod.ini line 3: [mod] autor = you: not a key this game version knows (ignored; docs/modding.md)`).

The `[settings]` section belongs to the built-in mods' pages (a file mod has no code to read a setting).

## Troubleshooting

| `mods.log` says | Meaning |
|---|---|
| `mod.ini line N: [x]: not a section this game version knows (ignored)` | A section name that is misspelled or from a newer game. |
| `mod.ini line N: not a key = value line (ignored)` | A line without `=`: comments start with `;` or `#`. |
| `mod.ini line N: [mod] k = v: not a key this game version knows (ignored)` | A misspelled key. |
| `format = N: this game version reads format 1` | The mod was made for a newer game: it still works with what this game knows. |
| `game = X: needs game version X or newer (this is Y): the mod is not loaded` | The mod says it needs a newer game (`game =`, "Compatibility"). Update the game or ask the mod's author. |
| `rules: held off: conflicts with X (higher on the list)` | Two On mods name each other in `conflicts =`: the lower one is off. Turn one off, or press **Use Both** on its panel. |
| `rules: requires X: it is off` / `not installed` | The mod needs another mod (`requires =`): press **Turn On** on its panel, or install it. |
