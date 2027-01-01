# Models (props, world pieces, creatures and characters, per part)

[Modding Guide](../modding.md) > Models

**What it changes.** The 3D meshes the game draws: props (crates, doors, the car), world pieces, and every creature,
person and boss, which are built from rigid **body parts**, each with its own model ID. **How the game uses it.** The
renderer draws your mesh where the game draws the model (same origin and units); the game's skeleton still poses it,
and the hit areas, collision and logic are the game's own. A person or human-bodied zombie can instead be replaced by one
skinned mesh: [rigged characters](../rigged_characters.md) (Highly Experimental).

## Where the files go

```
mods\models\<mod>\
    mod.ini                 optional; [model] sections for more control (below)
    models\                 <anything>_o<object ID hex>.obj | .gltf | .glb  (+ .mtl, .bin, PNGs)
    rig\                    <character>.glb: a rigged character (see the rigged characters page)
```

The simple way is the file name: `models\crate_o05e6.obj` replaces model `5E6`. A `[model]` section in `mod.ini` adds
scale, rotation, offset and the per-model-set choice.

## Model packs

A model pack draws a game model as another mesh: a prop, a piece of the world, or one body part of a creature. It is a
texture pack with `[model]` sections (`type = models` says so; `type = textures` works the same), so it follows the
Mods page's On / Off and load order like the texture packs, and its change applies the next time a chapter starts.
An example comes with the game, off by default: `mods\models\example-model\` (**Example: Model Pack**). It changes a
dead researcher in the Chapter 1 courtyard (model `5e6`, the one lying farther along the path) into the other one's
pose, turned a quarter.

**Visual only.** The renderer draws the new mesh where the game draws the model. The game's hit areas, collision and
logic are unchanged: a shot hits exactly what it hit before, the scores, the high scores and online co-op are the same
with the pack on or off, and in online co-op each PC may use its own packs (nothing is sent or compared). Tested: the
Chapter 1 test run ends on the same frame with the same score with the example on and off, with both model sets,
headless and rendered (see "For developers").

### Try the example

1. Options > **Mods** > **Example: Model Pack: On** (or start with `--mod example-model`).
2. Start Chapter 1. After the first zombies on the courtyard path, look at the two dead researchers on the grass: the
   left one lies in another pose.

### mod.ini

```ini
[mod]
name = My Model Pack
type = models
default = off
models = both                 ; the model sets this pack is for (arcade / pc / both)
lighting = native             ; native (default) or flat: how your pictures are lit on the arcade models
normals = file                ; file (default) or face: smooth shading from the glTF's normals, or flat faces

[model]                       ; one section per replacement ([model <any name>] works too)
id = 5e6                      ; the model replaced: its object ID in hex (0x optional)
file = models\crate.obj       ; .obj, .gltf or .glb inside the mod's folder, or game:<object ID>
scale = 1                     ; one number, or x, y, z
rotation = 0, 90, 0           ; degrees about x, then y, then z
offset = 0, 0, 0              ; x, y, z, in the model's own units
models = both                 ; arcade / pc / both: which Models setting this section is for
lighting = native             ; optional: this model's own (else the pack's)
normals = file                ; optional: this model's own (else the pack's)
```

| Key | Meaning |
|---|---|
| `id` | The model to replace, by object ID in hex (`5e6`, `0x94F`). Required |
| `file` | The new mesh: a file in the mod's folder (`.obj` with its `.mtl` and PNGs, `.gltf` with its `.bin` and PNGs, or `.glb`), or `game:<id>`: another model of the same chapter from the player's own game files. Required. A file outside the mod's folder is refused |
| `scale`, `rotation`, `offset` | Applied in this order, in the model's own space (x right, y up, z forward). A negative scale mirrors the mesh. Default: no change |
| `models` | `arcade`, `pc` or `both` (default): which Models setting the section is for, inside the pack's own `models =` |
| `lighting` | `native` (default), `flat` or `source`: see "Lighting and normals" below. In `[mod]` for the whole pack, in a `[model]` for that model |
| `scene_tint` | `0` to `1` (default `0.25`): with `lighting = source`, how much of the scene's light color the model takes. In `[mod]` or a `[model]`, as `lighting` |
| `source_light` | `<ambient>,<diffuse>`, each `0` to `2` (default `0.65,0.70`): with `lighting = source`, the soft light: the model's colors times `ambient + diffuse x` the light on its normals. Raise the ambient for a model that looks too dark, lower the diffuse for a flatter look. In `[mod]` or a `[model]` (a `[rig]` takes the `[mod]` one) |
| `brightness` | `0.1` to `4` (default `1`): with `lighting = source`, a multiplier on that light (1.2 = 20 % brighter; colors still stop at their full value). In `[mod]` or a `[model]`, as `source_light` |
| `normals` | `file` (default) or `face`: see "Lighting and normals" below. In `[mod]` or a `[model]`, as `lighting` |
| `frames` | A loop of meshes drawn in place of `file`, one per game frame: a file name with one number in it, `%02d` (two digits: `veins_00.glb`, `veins_01.glb` ...) or `%d`. Needs `frame_count`. `file` is then optional (see "Animated parts" below) |
| `overlay` | A second mesh drawn with the part: one file, or a loop (a name with `%02d`, as `frames`) |
| `frame_count` | `2` to `240`: how many files the loop has (numbered from 0). Every one must be there, or the section is left out with a message |
| `sides` | `both` (default) or `front`. With `front` a face is drawn only from the side its normals point to, as models made for back-face culling expect (an open shell whose inside should not show). Give the file its normals |
| `flat` | `all` (default) or `hit`. The game sometimes draws a model "flat": every polygon in one colour (the bosses' white hit flash; the Magician's arms as a dark red silhouette). With `hit` the model keeps only the white hit flash and otherwise draws its own pictures (for a new body that has no such silhouette) |
| `gun_flash` | `hotd2` or `hotd1` (default). For a pack's own gun flash (ids `2d`-`36` player 1's ten frames, `200`-`209` player 2's, `660` / `661` the ball that flies from the shot; players 3 and 4 take player 2's in their colors). With `hotd2` on `2d` the ball is drawn only when the shot hit nothing, as HOTD2 does, and the flash has the same size with PC models as with arcade ones. Shot Flash Size, Hit Sparks and Teammate Flashes work on it as on the game's own |
| `blood_effect` | `hotd2` or `hotd1` (default). For a pack's own blood spray (ids `7`-`23`, one a frame) and bleeding (ids `46b`-`4a3`). With `hotd2` on `7` the spray is sized by the hit as in HOTD2 (0.5 a plain hit, 0.75 a new wound, 1 the part destroyed) and blended by its picture's alpha throughout; on `46b` the bleeding is sized by the part's radius. Give their materials `"extras": {"blood": "shape"}` to have them in the player's blood color. The option Blood Particles works on them as on the game's own |
| `world_hits` | `hotd2` or `hotd1` (default). For a pack's own shot hits on the world (ids `74`-`89` walls and prop marks, `8a`-`9f` metal, `414`-`428` water). With `hotd2` on `74` they are drawn at HOTD2's size, and the wall and metal hit sounds play the pack's `sounds\code_A0F401.wav` (other), `code_A0F402.wav` (metal), `code_A0F405.wav` (water). |
| `afterimage` | `hotd2` or `hotd1` (default). For the Magician's afterimage (id `1c20`): `hotd2` draws the mesh in HOTD2's afterimage look: its picture unlit, times a colour by his phase (blue as he flies, red for the swoops; the Magician Afterimages mod's colours when it is on), 0.8 bright for 21 frames, then 0.4, gone after 27 frames (Hod2.exe 0x47D580). When and where they appear stays HOTD1's (the copies between two of them are put in, one a frame as HOTD2's), and in his last move (the barrage and the flight to it) they are white. With such a pack a model `id = hotd2-magician-aura` (a flat picture facing +z, its middle at his) is his red aura in that move. Use an additive material (`extras.hotd2_blend = add`) for HOTD2's see-through copies |

**Name entry laid out as HOTD2's.** `name_entry = hotd2` on the letter A's model (id `adb`): the keys stand on two pages of four columns, the names on their lower edge, the countdown between them (HOTD2's places, Hod2.exe `0x4813C0`), all letters at one size. The models are the pack's own; a model `id = f2b10300` (a flat picture in the screen's pixels, x -248..248, y -192..192) is the notebook behind them; `f2b10301` / `f2b10302` are the players' photos and `f2b10310`..`f2b10319` the places "1st".."10th" (the arcade's own header and "1ST 1P" lie under the notebook). Not with PC models nor online.

**Water splash of bodies and leapers.** Ids `f2b10200`-`f2b1021c` are its 29 frames (the game's own models `416`-`432`, which some of its shot's water splash shares: these draws have ids of their own). A pack's frames are made at HOTD2's size 1 and drawn at 1.5 for a falling body, 1 for a leaper. The splash's sound is the game's `code_A0110C`: a `sounds` file of that name replaces it.

The mesh is drawn in the model's own space: the same origin and units as the original, so a model exported with
`--export-models` lines up without any transform. A model the chapter does not have is skipped. When two packs replace
the same model, the higher one on the Mods page wins; inside one pack, the first `[model]` for an ID wins, then the
old way of naming a file `models\<label>_o<id>.obj` (textures.md).

**Materials.** As with OBJ models in texture packs (textures.md): a material named as the export names
it (`tex_<texture ID>-c<entry>` on the arcade, `page_p<page>` on the PC) draws the game's own texture with the game's
colors and lighting; any other material draws its picture (OBJ `map_Kd`, glTF `baseColorTexture`, PNG only), or its
color (OBJ `Kd`, glTF `baseColorFactor`). `game:<id>` keeps that model's own textures. Faces of a file are drawn from
both sides; normals come from a glTF's `NORMAL` (else they are made per face): "Lighting and normals" below.

**Blood shapes.** A glTF material with `"extras": {"blood": "shape"}` draws its picture as the blood colour the player
chose (Blood Color, Custom, Rainbow Blood) times the picture's brightness, alpha from the picture: give it a greyscale
picture (white = the full blood colour). For pools, puddles and splatters on a custom model (hotd2-effects.md).

**Blood marks.** A glTF material with `"extras": {"blood": "mark"}` keeps its picture, except that with **Rainbow Blood**
on, its blood-red texels (the same test as below) cycle in hue, their shading kept. Blood Color and the mod off leave it
as painted. It works on the creatures that have a mark (the boss Magician: [rainbow-blood](rainbow-blood.md)). Where a
picture has other red that must stay, give the mark its own material (an overlay of just that area).

**Painted blood (wounds).** A glTF material with `"extras": {"blood": "wound"}` keeps its picture as painted except
its blood-red texels (red ahead of green and blue by 62 % of the red or more, fully at 82 %; skin, lips and brown hair
stay under that): those take the blood color the player chose (Blood Color, Custom, Rainbow Blood) at the texel's own
brightness. For wound and stump pieces painted red, on models and rigs alike (arcade `lighting = source` and the PC
models). With Rainbow Blood a rig's wounds take its creature's color, as the game's own creatures do.

**Transparency.** A picture's alpha cuts it: texels under half alpha are left out (OBJ, glTF `OPAQUE` or no
`alphaMode`, as always). glTF `alphaMode: "MASK"` uses its `alphaCutoff` instead (0.5 when not given). glTF
`alphaMode: "BLEND"` draws soft edges (hair, lashes, frayed cloth): the texels of alpha 0.9 and over are drawn solid
with the rest of the model, the softer ones blended over what is behind them, after every solid polygon of the scene.
Blended texels of one model are drawn in the file's triangle order (no sorting), so keep a material's soft parts to its
edges; a whole hair cap made one `BLEND` material works, since its solid middle hides by depth.

**glTF 2.0.** `.gltf` (JSON, with a `.bin` file or `data:` URIs) or `.glb` (binary). The default scene's meshes are
read with every node's transform (matrix or translation / rotation / scale); triangles, strips and fans; positions
the first texture coordinates and the normals (`NORMAL`); pictures as files, `data:` URIs or inside the `.glb`. Not used in a `[model]`: skins
(a skinned mesh comes in its bind pose, with a message; a rig mod uses them: ../rigged_characters.md) and morph targets, JPEG pictures (the
material's color instead), sparse accessors (the file is refused). glTF's axes are taken as they are, the same as an
OBJ's, so a model exported to OBJ, imported into Blender and exported again as glTF stays where it was.

**Broken files.** A file that cannot be read (a bad face index, a truncated or malformed glTF, a buffer outside its
file, more than a million triangles, a file over 64 MB) leaves its model as the game draws
it and writes one line to the log (`mods: ... (model 5E6 left as it is)`). A `[model]` without `id` or `file`, or with
a missing file, is left out with its mod.ini line number. Nothing stops the game.

### Animated parts (loops)
A part can play a loop of meshes, one per game frame, like the worms and veins on HOTD2's Magician (which plays 40
models a node in turn). With `frames` the part itself changes each frame; with `overlay` a second mesh is drawn on top
of the part (the fixed `file`, or a `frames` loop) and can loop too:

```ini
[model]
id = 1c24                          ; the Magician's left upper arm
file = models\boss5_larm.glb       ; the arm itself (fixed)
overlay = models\boss5_worms_%02d.glb   ; the worms on it: boss5_worms_00.glb .. boss5_worms_39.glb
frame_count = 40
```

The frame drawn is the game's frame counter mod `frame_count` (60 frames a second): the same frame on every machine,
so online play and replays look the same, and the loop never changes the game itself (drawing only). All frames share
the same transform (`scale`, `rotation`, `offset`) and lighting keys, are in the part's own space like `file`, and
share their pictures: frames that use the same picture (the same material name and pixels) use one picture slot, so a
40-frame loop costs no more slots than one frame. In the Gallery the loops play by the Gallery's own clock.

### Lighting and normals

**Lighting (arcade models).** The arcade draws its own textures through the chapter's color table: each texel is a base
color and a brightness, looked up in the table at the polygon's light. That table is where a scene's look lives (the
Chapter 1 sunset, the night, the Chapter 4 reds, the grey flashback), and it bends the light in its own curve.

- `lighting = native` (the default from v1.5.0): your pictures are drawn the same way. When the pack loads, each texel is
  matched to the table: a picture made from the replaced model's own export (its colors within 2 steps) takes that
  model's own base colors, so it follows the scene's color swaps exactly like the original (an export put back draws as
  the original); any other picture is kept as it looks (its colors are what the screen shows at full light) and drawn
  through the table's neutral rows, the ones no scene swaps, so its own colors stay and only the light changes. The
  model also takes the replaced model's lighting parameter (a creature's own brightness). A material without a picture
  (`Kd` / `baseColorFactor`) goes through the neutral rows too.
- `lighting = flat`: the picture's colors times the polygon's light, with lighting parameter 0, as before v1.5.0.
- `lighting = source`: the picture's own full colors (8 bits a channel, no color table) times a smooth light, the way
  later Sega hardware (HOTD2's NAOMI) draws: a soft ambient light plus the scene's light direction on the file's normals
  (the lit side a little over the picture's own color, the dark side about half of it, no blown highlights), and a
  light tint toward the area's light color (the sunset's orange, the night's blue) by `scene_tint` (0 = the picture's
  colors only, 1 = the full scene color; 0.25 by default). The arcade monitor curve is not applied to these pixels. Use
  it for models made for a modern display (converted from later games, painted in Blender); `native` keeps them in
  HOTD1's palette. A material without a picture draws its `Kd` / `baseColorFactor` color the same way.

With `source`, Chapter 1 (frames 900 / 2300) against HOTD2's own videos: a converted zombie's skin mean (107, 76, 53),
brightness 10 / 50 / 90 % = 52 / 73 / 123 (HOTD2: (109, 78, 50), 53 / 79 / 119), jeans (44, 69, 85) (HOTD2: (46, 70, 90)).

Measured (Chapter 1, frames 740 / 2000 / 2300): HOTD1's own zombie parts exported and put back as pictures differ from
the game's own drawing by an RMS of 5-6 levels a channel with `native` (63-84 with `flat`, which drew them warmer and
1.6 times brighter) on the pixels showing the same part. The PC models have no lighting: both values draw the pictures
as they are there. A rig ([rigged characters](../rigged_characters.md)) is drawn `flat`, or with `lighting = source` the same soft light as a model; with `normals = file` it is shaded smoothly too (its normals skinned every frame, or made smooth when the file has none).

**Normals.** `normals = file` (the default): a glTF's own `NORMAL` per corner is used for the polygon's light on the
arcade models, so a mesh authored with smooth normals shades smoothly (the light is worked out per pixel from them;
which side of the face you see still comes from the face). A file without `NORMAL`, an OBJ, and `normals = face` use
each face's own normal (flat shading, as before v1.5.0).

### Which IDs (arcade and PC models)

The arcade and the PC models mostly use the same object IDs (the props, the world pieces, the creatures' parts: the
example's `5e6` and `5e4` are the same in both). Some differ: the opening's car is `94f` (body) / `950` (door) /
`953` (tire) in the arcade models but `1d36` (body) / `1d37` (door) in the PC models, and some models exist in only
one set (the arcade's unused Hermit head `1ac6`). Write one `[model]` per set with `models = arcade` / `models = pc`
when the IDs differ.

How to find an ID:

- `hotd --export-models <folder> --model-ids <id,...> [--models pc]` writes each model as `<label>_o<id>.obj`
  (arcade labels are the game's own names, e.g. `sitai_ken_b_o05e6.obj`), a starting point for your own mesh.
- `HOTD_IDSHOT=1 hotd --render --shot-at <frame> --shot-dir <folder> --frames <frame + 10>` (advanced, headless) lists
  every model drawn on that frame (`render: id ... arcade 0x5e6 (sitai_ken_b) placement 0x5e6 at -150.0 -25.0 -1300.0`)
  and writes `ids_f<frame>.png`, each model in its own flat color.

### Making one from your own files

The game's files are not shipped and must not be shared, so a pack either uses `game:<id>` (the mesh comes from each
player's own files when the chapter loads, as the example does) or holds only what you made:

1. `hotd --export-models C:\work\export --model-ids 5e4` (add `--models pc` for the PC models).
2. Edit the `.obj` in any 3D tool (or export it as glTF). Keep it in the same space.
3. Put your file in `mods\models\my-pack\models\` and point `file =` at it.
4. Share only meshes and pictures you made, never the exported ones as they are.

## Creatures and characters

Every creature, person and boss is built from rigid **body parts**, each its own model ID, posed by the game's
skeleton (zombie head `781`, the Chariot's parts, Sophie's parts...). A part can be replaced like a prop: give the new
mesh in that part's own space (`--export-models` gives it: the joint at the origin, the part's own axes) and the game's
skeleton moves it. The pivots, the part tree, the hit areas and the damage models (the `_dam` parts the game swaps in
when a part is shot) stay the game's; replace the damage parts too if you want them to match.

## Skinned characters (rig swaps: Highly Experimental)

One rigged mesh for a whole character (a glTF / GLB with a skin: joints and weights) replaces a person or a human-bodied
creature, moved by the game's own animation, and can bring its own animation clips: **[rigged characters](../rigged_characters.md)**
(the game's skeletons and standard bone names, the automatic matching and how to fix it, exporting from Blender,
what a rig replaces, custom animations, the limits). Drawing only: the hit areas stay the game's parts'. Per-part model
packs (above) stay the way to replace the dogs, the small creatures and the bosses.

## Items for the Gallery's HOTD2 section

A HOTD2 mod (its `mod.ini` or a member of its pack says `franchise = HOTD2`) can show models of its own under **Items** in the
Gallery's HOTD2 section. They replace nothing in the game. One `[item]` section each, in `mod.ini`:

```ini
[item]
name = Gold coin              ; the entry's name (40 characters at most; a name the game's languages\*.txt have is translated)
file = items/coin.glb         ; the model (.glb / .gltf, inside the mod's folder)
text = A bonus item.          ; optional: its description
chapter = 1, 2                ; optional: where it appears in its own game (as a [character]'s)
group = creature              ; optional: listed under Creatures instead of Items
step = items/coin2.glb        ; optional, any number: more models after file =, stepped through with Motion
```

A section without a name or whose file is missing is left out (`mods.log` says so).

## Editing an exported OBJ

```
hotd --export-models <folder> --model-ids 781,a23 [--models arcade|pc]
```

This writes `<folder>\<arcade|pc>\models\<label>_o<id>.obj` with its `.mtl` and pictures. The model stays in its own
space (x right, y up, z forward, left-handed), so it keeps the same origin and the same part layout. Edit it in any 3D tool,
then put it in a pack's `models\` folder. The file name must end with `_o<object ID in hex>`.

- Materials keep the export's names: `tex_<texture ID>-c<entry>` on the arcade, `page_p<page>` on the PC. While their
  picture is unchanged, they draw the original texture, with the game's colours and lighting. If you repaint the
  picture, your version is drawn over the original's colours, like a texture picture.
- Any other material with a `map_Kd` PNG draws that picture, lit like the game's own textures on the arcade (`lighting`, above). A material without
  a picture uses its `Kd` colour.
- OBJ: `v`, `vt`, `f` (polygons, negative indices), `usemtl`, `mtllib` (`newmtl`, `Kd`, `map_Kd`). Normals are computed
  per face, and faces are drawn from both sides.
- **What works:**
  - **Props and world objects:** replace any model by its ID.
  - **Animated creatures:** each body part is its own model ID (for example the zombie head is `0x781`), posed by the
    game's skeleton. Replace a part with a model in the **same part space**. The export gives you that space. Moving the
    pivot or merging parts is not possible, because the skeleton and the hit areas are the game's.
  - **Hit detection:** it never changes. Shots use the game's own collision.
- glTF 2.0 (`.gltf` / `.glb`), a scale / rotation / offset, `game:<id>` (another model of the player's own files) and
  per-model-set IDs: a `[model]` section in `mod.ini` (above).


## Tutorial: a giant dead researcher

Goal: replace a prop with a bigger copy of itself. Any 3D tool works (Blender is free); this one only scales.

1. **Export the model** (your own files): `bin\hotd.exe --export-models C:\work\export --model-ids 5e6`. It writes
   `sitai_ken_b_o05e6.obj` and `.mtl` (the dead researcher lying on the Chapter 1 courtyard path) under `C:\work\export\arcade\models\`.
   (`--export-all` writes every model, as glTF and OBJ, and `models_index.tsv` lists the IDs and names.)
2. **Make the mod folder** `mods\models\my-model\models\` and copy both files there. **Keep the file name**: it must end in
   `_o` + the object ID (`_o05e6`).
3. **Edit the mesh**: in Blender import the OBJ (keep the axis settings the same on import and export), select everything,
   scale it 2.5 times and export the OBJ over the file. (A text editor works for a test: multiply the numbers of the `v` lines.)
4. **Start the game**, a new mod is On. In Chapter 1, the dead researcher on the grass to the right of the path (after the
   first zombies) is now 2.5 times as big. Shots still hit exactly where they hit before.
5. **Read `mods.log`**: under `[my-model]  ON`: `changes:  model 5E6  <- sitai_ken_b_o05e6.obj`.

For more control (scale, rotation, offset, the arcade-only or PC-only choice, another mod's model by `game:<id>`), use a
`mod.ini` with a `[model]` section instead of the file-name rule (above).

## Limits

- Per-part packs do not move pivots, merge parts or change the hit areas (they are the game's skeleton).
- A skinned mesh in a `[model]` comes in its bind pose; morph targets and JPEG pictures are not used; `game:<id>` takes a model of the same chapter only.
- Faces are drawn from both sides, lit by the glTF's normals (else per face); up to a million triangles and 64 MB a file.
- Arcade models: 2047 pictures of custom models a chapter at most, one per material. Materials with the same picture (the same pixels, also from different files) drawn the same way share one. A big pack that runs out draws the rest of its models' pictures plain, and `mods.log` names the mod and the first model without one. Tip: give each part one material with one picture (an atlas).
- New creature types or new behavior are not possible (the game's code).

## Troubleshooting

| `mods.log` says | Meaning |
|---|---|
| `... (model 5E6 left as it is)` followed by a reason | The file could not be read (bad face index, truncated glTF, a buffer outside its folder ...): the game's own model is drawn. |
| `[model] left out: ...` with a mod.ini line number | The section has no `id` or `file`, or the file is missing. |
| `file = ...: outside the mod's folder (refused)` | A path with `..` or an absolute path: put the file inside the mod's folder. |
| `game:5E6 is not in this stage (left as it is)` | `game:<id>` takes a model of the same chapter only. |
| nothing in `changes:` | The ID in the file name is not a model of that chapter or the wrong model set (`models = arcade / pc`). |
