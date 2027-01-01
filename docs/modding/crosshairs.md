# Custom crosshairs

[Modding Guide](../modding.md) > Crosshairs

**What it changes.** The players' sights. The PNGs go in a `crosshairs` folder (your own, or a mod's) and you pick them
in the menu; a mod can make one of its own the default while it is On. **How the game uses it.** Options > Video > Crosshairs (the Firing Range) lists the loose PNGs
and folders as "Custom: <name>"; the picture is drawn at the aim, tinted with the player's color or as it is.

## Where the files go

Your own crosshair pictures: put PNG files in the **crosshairs** folder in the settings folder (next to `launcher.ini`;
the portable copy: `settings\crosshairs\`), or in `data\crosshairs\` in the game's folder. Options > Video >
Crosshairs (the Firing Range): the **Crosshair** row's help line shows the settings folder's one (made on the first visit).

- A loose PNG (`skull.png`): one choice named after the file, tinted with the player's colour.
- A folder with `crosshair.png`: one tinted choice named after the folder; with `p1.png` (and `p2.png`) instead: drawn
  as they are (`p2.png` for player 2).
- White on transparent works best for the tinted ones.
- **Color.** `p1.png` / `p2.png` are drawn as they are. With `recolor = on` in the set's `sight.ini` the Crosshair Color option
  colors them too: the shading, dark outlines and grey parts stay; the player's own color shows the pictures untouched.
- **Size.** One picture pixel is one screen pixel at 1080 lines. Pictures made for an older screen: put a `sight.ini` beside
  them with `lines = 480` (the screen height they were drawn for, 240 to 2160): a 32 x 32 sight of a 640 x 480 game is then
  72 pixels at 1080 lines, as large as it was there.

## A mod's own crosshairs

A mod (or a pack's member) can bring crosshairs: a `crosshairs\` folder with the same layout as above. Its sets join the
list in Options > Video > Crosshairs while the mod is On (the player's own sets win on equal names). One line in its
`mod.ini` makes one of them the default:

```ini
[mod]
name = Red Sights
crosshair = Red ring        ; the set crosshairs\Red ring\: every player's crosshair while the mod is On
```

- A player who picks another crosshair while the mod is On keeps that pick (for this mod, also after a restart).
- Turning the mod Off gives everyone the crosshair they had before. Nothing of theirs is written over (`crosshair=` in
  `launcher.ini` stays; picks made over a mod's are the `modsight1=` ... `modsight4=` lines).
- `mods.log` says which mod's crosshair is on. Two On mods with one: the higher on the list.

## Tutorial: a ring crosshair

1. **Draw a PNG**: white on transparent works best (64 x 64 is plenty; any size is scaled). Save it as `ring.png`.
2. **Put it in the crosshairs folder** of the settings folder (next to `launcher.ini`; in the portable package
   `settings\crosshairs\`). The folder is made the first time you open Options > Video > Crosshairs (its help line names it);
   `data\crosshairs\` in the game folder works too.
3. **Pick it**: Options > Video > **Crosshairs** (the Firing Range) > the **Crosshair** row > **Custom: ring**. The player's color tints
   it (a **folder** with `p1.png`, `p2.png` is drawn as it is, per player).
4. **Check**: the sight in Chapter 1 is your ring. (Without a window: add `crosshair=9` and `crosshaircustom=ring` to
   `launcher.ini` and take a `--render --shot-at` picture.)

There is no `mods.log` line for your own crosshairs folder (only for a mod's); a PNG that is not a PNG is skipped.

## Limits and troubleshooting

- Crosshairs are PNGs only; a HUD mod's `hud\` sprites can restyle the game's own sights (PC sprite `p45e`), see [hud](hud.md).
- Rainbow Blood's "HUD & Crosshair" setting colors the sights through the rainbow ([rainbow-blood](rainbow-blood.md)).
- A crosshair that does not show: the folder is not the settings folder's `crosshairs\` (the help line under the Crosshair row names it), or the PNG has no alpha / is not a PNG.
