# Texture packs (pictures and colors)

[Modding Guide](../modding.md) > Textures

**What it changes.** The pictures on the 3D models: the arcade's textures (a hash ID, plus a per-color-entry form) and the
1998 PC's texture pages. A pack can replace a picture, or recolor one with a rule (blood color, tint, hue) with no
picture at all. **How the game uses it.** The renderer packs the pack's pictures into an atlas and looks them up by the
texture's ID in the fragment shader; the arcade's lighting, palette animation and color swaps are kept on top. Visual
only: in online co-op each PC uses its own packs.

## Where the files go

A pack is a folder (the older places also work: `data\mods\<pack>\`, the settings folder's `mods\<pack>\`, `--mods-dir`: see [the mods folder](mods-folder.md)):

```
mods\textures\yellow-blood\
    mod.ini                 (optional)
    textures\               PNGs, named by texture ID (sub-folders are fine)
    models\                 OBJ + MTL + PNG, named by object ID
```

`mod.ini` (every line is optional):

```ini
[mod]
name = Yellow Blood
author = you
version = 1
description = ...
models = arcade         ; arcade / pc / both (default both): the model source the pack is for

[recolour]
blood = #FFD820         ; the blood colour (works like Blood Color: Custom; only while Blood Color is Red)
*-c1023 = tint #FFD820  ; <pattern> = tint #RRGGBB | hue <degrees> | multiply #RRGGBB
```


## Turning packs on and off

A texture pack is one kind of mod (`type = textures`, the default): the folder, `mod.ini` and the Mods page are
explained in [Modding Guide](../modding.md). In short: Options -> **Mods**. Every mod found has a row (On / Off). Mods
that are On come first, by priority: when two packs replace the same texture, the higher one wins. **Move Up** raises
a mod. A texture pack's change applies the next time a chapter starts. The choices are saved in `launcher.ini`
(`mods=a,b` for the On mods in order, `modsoff=c` for the Off ones). A new pack is On by default (`default = off` in
its `mod.ini` keeps it off until switched on).

Command line: `--mod <pack>` (you can repeat it) uses only those mods, and the first pack wins. `--no-mods` uses none.
`HOTD_NO_MODS=1` turns texture packs off in the renderer.


## Texture IDs (file names)

A picture's ID is the **last part of its file name, after the last `_`**. Anything before that is up to you
(`zombie-face_3f09c1d2aa804b17.png` and `3f09c1d2aa804b17.png` are the same texture).

| Models | ID | Meaning |
|---|---|---|
| PC | `p<page>` (e.g. `page_p0550.png`) | A `BIGGER.VMC` page, 256 x 256, holding many small textures. |
| Arcade | 16 hex digits (e.g. `neil_kao_0adc233bed58a045.png`) | A hash of the texture's texels and size. The same picture has the same ID in every chapter and texture area. |
| Arcade | `<16 hex>-c<entry>` (e.g. `..._63749d296fdbe8ae-c1023.png`) | The same texture, but only where it is drawn in polygon palette entry `<entry>`. Entry 1023 is the blood colour. |

The arcade colours its 4-bit textures per polygon (palette entry, lighting, colour tables). So one arcade texture can show
in several colours. A plain `<hash>.png` applies everywhere the texture is drawn, and `-c<entry>` applies to one colour
only. The export lists the entries each texture uses (`palettes` column).

### Pictures

- PNG files of any size up to 4096 x 4096 (pictures larger than 2048 are halved to fit). Any colour type works, but not
  interlaced PNGs. Alpha is kept, and pixels with alpha under 50 % are transparent.
- A picture of a different size than the original is stretched over the same area and filtered, so HD packs work.
- **Arcade:** the export writes each texture's colours at full light. The game then compares your picture with that
  reference:
  - Your picture is an edit of the export: your changes are added on top of the game's own colour for each pixel. Lighting,
    palette animation and the colour swaps the game makes (the bright red blood) all stay. An unchanged picture looks
    exactly like the original, and it is skipped.
  - Your picture is repainted, or comes from another chapter's colours: your colours are used at the game's brightness.
- **PC:** your picture's colours are used as they are. The grey look applies to them too.


## Exporting your textures (a starting point)

```
hotd --export-textures <folder> [--models arcade|pc]
```

This writes `<folder>\arcade\` or `<folder>\pc\` with one PNG per texture, named `<label>_<id>.png`. The label is the first
model that uses the texture. It also writes `index.tsv`, which lists for each texture its ID, file, size, flags (`blood`,
`translucent`), chapters, palette entries and the models that use it. For every arcade texture drawn in the blood colour,
it also writes `blood-<label>_<id>-c1023.png`.

The files are made from **your** ROMs or PC install. Don't share exported game art. Share only what you drew yourself.

### Example: yellow blood (arcade)

1. `hotd --export-textures C:\work\hotd-export`
2. Copy the `blood-*-c1023.png` files into `mods\textures\yellow-blood\textures\`.
3. Recolour them yellow in any editor.

Or, with no pictures at all, use a `mod.ini` like the one above (`*-c1023 = tint #FFD820` plus `blood = #FFD820`). The PC
release already has yellow blood (Blood Color: Yellow). On the arcade, the wounds painted on the bodies are separate
textures in skin palettes, so recolour those by name if you want them changed too.

## Recolour rules

In the `[recolour]` section, write `<pattern> = <operation>`. The pattern is matched against `<label>_<id>` and against the ID
alone, where `*` matches anything and `?` matches one character. Examples: `*-c1023`, `neil_kao_*`, `p0550`.

The operations are:

- `tint #RRGGBB`: each texel's brightness, in that colour.
- `hue <degrees>`: shifts the hue.
- `multiply #RRGGBB`: multiplies each channel by that colour.

Rules apply on top of a pack's picture, or on top of the original's exported colours. The `blood = #RRGGBB` key sets the
blood colour, the same way the Custom blood colour option does.


## Blood shapes: your own blood that keeps Blood Color and Rainbow Blood

A normal picture for the blood is drawn in its own colors, so Options > Blood Color (Red / Green / Custom) and the Rainbow
Blood mod would not change it. A **blood shape** is a picture where only the *brightness* (and the see-through parts)
count: the game colors it with the blood color the player picked, the custom color, or the rainbow. Use one for blood
splashes that should follow the options.

- **Arcade models:** name the picture of the blood colour entry `<id>-c1023.blood.png` (the same ID as the export's
  `blood-<label>_<id>-c1023.png`; a plain `<id>-c1023.png` next to it wins and the shape is left out). Paint it in grey
  (any colors work, only their brightness counts). Where the picture is as bright as the export, the blood looks like the
  game's own; brighter parts are lighter, darker parts darker, and transparent parts (alpha under 50 %) are cut out.
- **PC models:** keep the page picture `p<page>.png` as it is and add a mask `p<page>.blood.png` (any size: stretched
  over the page). White parts of the mask are blood: those texels of your page picture become the Blood Color's tint
  (Custom colors and the Rainbow too) times their own brightness; black parts stay as painted. Soft masks blend.
  A mask without a page picture of the same pack is left out.

Why a file name and not a `mod.ini` rule: it is per picture (one pack can mix normal and blood-shape pictures), it works
for every pack without editing `mod.ini`, and it is visible in the folder. Packs without these names draw exactly as before.
`mods.log` lists each one as `blood shape <id>`; a bad file (not a PNG, wrong name, a mask with no page) is skipped there
with a message and the game's own blood is drawn.

On the PC models the preset colors (Red, Green, Blue, Purple, Yellow) are approximate hues of the original pages.

### Tutorial: a blood shape (arcade)

1. Export (`hotd --export-textures C:\work\export`) and copy one `blood-*-c1023.png` into `mods\textures\my-blood\textures\`.
2. Rename it from `..._<id>-c1023.png` to `..._<id>-c1023.blood.png`.
3. Open it in any editor and paint your splash shape in grey (white = bright blood, dark grey = dark).
4. Start a chapter and shoot a zombie: the blood has your shape. Switch Options > Blood Color to Green or Custom (or the
   Rainbow Blood mod on): the same shape, in that color.
5. `mods.log` has `blood shape <id>  <- ...` under your mod.

For the PC models: copy `page_p<page>.png` from `--export-textures ... --models pc`, add a white-on-black
`page_p<page>.blood.png` marking where the blood texels are, and start a chapter with Models: PC.

## Tutorial: a checkerboard ground

Goal: paint over one of the 1998 PC game's world pictures and see it in game. (About 5 minutes. Use any image editor that
saves PNG: Paint.NET, GIMP, Krita ...)

1. **Export the originals** (from your own game files): in the game folder open a command prompt and run

   ```
   bin\hotd.exe --export-textures C:\work\export --models pc
   ```

   It writes `C:\work\export\pc\page_p0512.png` ... (one PNG per texture page) and `C:\work\export\pc\index.tsv`.
2. **Make the mod folders**: `mods\textures\my-textures\textures\`.
3. **Copy `page_p0520.png`** from the export into that folder. (Page `p0520` holds the Chapter 1 ground; the `used by`
   column of `index.tsv` lists the models of each page. Not sure which page is which? Copy several and look.)
4. **Edit it** in your image editor: paint a checkerboard over it. Keep it a 256 x 256 PNG (any size works: a different size
   is stretched over the same area).
5. **Start the game**: Options > Video > Models: **PC**. A new mod is On: **my-textures** is on the Mods page. Start Chapter 1: the
   ground carries your pattern. Pictures of a pack apply from the next chapter start.
6. **Read `mods.log`** (Options > Mods > Open Mods Log): under `[my-textures]  ON` there is the line

   ```
   changes:  texture p0520  <- world_p0520.png
   ```

Arcade models work the same with 16-hex-digit IDs (`hotd --export-textures C:\work\export --models arcade`, files
`<label>_<id>.png`); an arcade picture you only recolor keeps the game's lighting ("Pictures" above).

Without a window (to check a pack, or to take a picture): `bin\hotd.exe --models pc --render --size 1280x720 --autofire
--lives-kept 1 --chapter 1 --default-route --frames 960 --shot-at 900 --shot-dir C:\work\shots --mute` writes
`render_f900.png` of the 900th frame; add `--no-mods` for the same picture without your mod.

## Limits and what is not covered yet

- Not there yet: mip levels for large pictures. Pack pictures are filtered but not mip-mapped, so HD pictures shimmer a little far away.
- Not there yet: arcade palette rules (recolour a palette entry, including animated ones like the fire lamps) without pictures.
- Each stage's pictures are packed into 2048 x 2048 atlas layers, with at most 31 layers. That is about 500 MB of
  pictures at most, so a full HD repaint of every arcade texture at 4x does not fit yet.


## Troubleshooting

| `mods.log` says | Meaning |
|---|---|
| `not something this game version uses ... folders: textures, ...` | The folder is not called `textures`. |
| no `changes: texture <id>` line for a file | The ID after the last `_` of the file name is not a texture ID: compare with the export's `index.tsv`. |
| a picture "does nothing" | A picture identical to the export is skipped on purpose (it looks like the original): edit it. Packs apply from the next chapter start. |
| the blood stays red | `blood =` works only while Blood Color is Red, and the Rainbow Blood mod overrides it; or the wounds are other textures: recolor those by name. |
