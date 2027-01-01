# The Typing of the Dead 0 back prop

[Modding Guide](../modding.md) > TotD0 back prop

**What it changes.** The object the players carry on their backs in the Typing of the Dead 0 cut-scenes. **How the
game uses it.** A model pack replaces a built-in model whose `id` is the name `totd-typewriter` instead of a number.

Background: in the Typing of the Dead 0 mode the players carry an old typewriter on their backs in the cut-scenes (Options >
Gameplay > Typing of the Dead 0 > **Typewriter in Cut-scenes**). That typewriter ("Low Poly Typewriter" by Jerd, CC0,
with the game's own shading) is the default and ships with the game. A model pack can draw something else there (a
book, a lantern, a chair, your own typewriter) with one `[model]` section whose id is the name instead of a number:

## Where the files go and the section

```ini
[model]
id = totd-typewriter          ; the back prop (not a hex object ID)
file = game:5e4               ; or models\my_prop.obj / .gltf / .glb in the mod's folder
scale = 1
rotation = 0, 0, 0
offset = 0, 0, 0
models = both
```

- It is the same `[model]` section as above: the same `file` forms (`game:<id>` from the player's own files, or your own
  OBJ + MTL + PNG / glTF / GLB), `scale`, `rotation`, `offset` and `models`. A higher mod on the Mods page wins; mods
  Off, or no mod that replaces it: the built-in typewriter.
- **Where it is drawn.** Only where the typewriter is: Typing of the Dead 0, in the cut-scenes, and only while Typewriter
  in Cut-scenes is On (Off: nothing on the back, with or without a mod). A mod never adds anything to other modes or to
  play.
- **Its space.** Your mesh is placed in the typewriter's own space, before the game straps it on: y up (out of the
  back), its front at -z (the keys; they face up the spine), x across the shoulders; 1 unit is the original typewriter's
  unit (it is 4.3 wide: about the width of the shoulders). The game then scales it by 1.1, tilts it 18 degrees toward the
  head and puts its base on the upper back. So centre your model's base at the origin, standing on y = 0, and use `scale`
  / `rotation` / `offset` to fit. Testing: `HOTD_TYPEWRITER_TUNE=scale,x,y,z` (the chest's space) moves the whole prop.
- **Lighting and texture.** Arcade models: lit by the game's light (a harsh light table row; the built-in typewriter uses the softer row 12 and a baked satin look of its own), so it has
  shaded sides like the creatures; its own picture is drawn through that light. PC models: THOTD.EXE has no lighting, so
  untextured colors (OBJ `Kd`, glTF `baseColorFactor`) are shaded by their faces' direction as the built-in typewriter
  is; a picture is drawn as it is (paint the shading into it). Pictures follow the PNG rules of textures.md.
- **Visual only**, like every model pack: nothing about the game changes, and online co-op sends nothing: each PC sees
  its own prop.

An example ships, off by default: `mods\models\example-typewriter\` (**Example: Back Prop**), which swaps the typewriter
for another model from the player's own game files.
## Tutorial: a bigger book on your back

(The back prop only shows in the **Typing of the Dead 0** mode, in its cut-scenes. You need no art: this one swaps in another
of the game's own models from your game files.)

1. **Make the mod folder** `mods\models\my-prop\` with this `mod.ini`:

   ```ini
   [mod]
   name = My Back Prop
   author = you
   type = models

   [model]
   id = totd-typewriter
   file = game:5e4
   scale = 1.5
   ```

   (`game:5e4` is a Chapter 1 model; your own OBJ / glTF / GLB goes in the mod's folder and `file = models\my_prop.glb`.)
2. **Start the game**: the new mod is On. Options > Gameplay > Typing of the Dead 0 > **Typewriter in Cut-scenes** must be On
   (it is by default). In a Typing of the Dead 0 cut-scene the players carry your prop instead of the typewriter.
3. **Read `mods.log`**: under `[My Back Prop]  ON` the `changes:` line names the model (`model F2007E57` is the prop's internal ID).
4. Switch the mod Off: the built-in typewriter is back.

## Troubleshooting

| Symptom | Meaning |
|---|---|
| Nothing on the back | Typewriter in Cut-scenes is Off (Options > Gameplay > Typing of the Dead 0), or the cut-scene is not in TotD0. |
| `game:<id> is not in this stage` | `game:<id>` takes a model of the same chapter only. |
| The prop is in the wrong place or size | Center the base at the origin standing on y = 0 and tune `scale` / `rotation` / `offset`. |
