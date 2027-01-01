# Character Creator (Experimental, v1.5.0)

The user's own idea (2026-12-17; SM64CoOp has a similar feature: the idea only, none of its code). The player builds a
character from the game's **own** bodies and part models (no new art) and plays it: Character Select offers it as an
extra card, and the cut-scenes, the ending and The Typing of the Dead 0's typewriter scenes draw the seat's body with
its parts. Gameplay stays first person; the game logic is the base character's exactly (draws only).

## Where

- **Extras > Character Creator**: the list of characters at the left (yours, then the character mods', read-only), the one
  under the focus in the middle, Edit / Copy / Share Code / Delete at the right, New Character and Paste Code below. A
  character's page (both menu styles, the same places): the parts at the left (Body, Head, Top, Bottom, Colors, Size, Hurt
  Sound), the character in the middle (Arcade or PC models, as Video > Models), the part's choices at the right. Click the
  name under the character to type another. **Save** writes the file (Back asks when something has changed), **Undo** goes
  back a step at a time, **Reset** gives the body's own head, clothes, colors and sizes (Undo brings the look back).
- **Colors**: Skin, Hair, Top and Bottom each have the model's own color, 20 colors and **Custom** (hue, saturation,
  brightness). The color is the area's typical tone; the texture's own shading stays: folds and dirt are darker by the
  same ratio, light parts lighter by it and rolled off before white (`charTone`). The gun, the weapons, the eyes, the glasses
  and the zombies' wounds keep their colors. On a bare zombie the Top color covers the bare chest and arms.
- **Blood** (Creature): the painted wounds and the hit marks when he is hurt: Default (the game's Blood Color, or a pack's Creature / Player
  Blood), any color, or Rainbow. It wins over a pack's options for his body. Skin and clothes colors never reach the wounds.
- **The Magician** is a picture under Body > Creature: no Head / Top / Bottom / Size; Skin (face), Horns, Armor, Flesh and Blood, which is only
  the scar on his eye (black with the PC models: the tab is off there). A HOTD2 pack's Magician takes the same colors; as a character of the HOTD2 tab he and the recap's have them too, with Veins and Worms (`rig_mix.cpp magicianArea`, by his pictures' names).
- **Hurt Sound**: picking one plays it; the play arrow at the left plays the current one. Rogan / G: the two cries of a lost life (not the
  scene cry of the Hangedman fight). Man / Woman: the screams of a civilian killed by a creature (with a pack's Civilian
  Voices on, that pack's death scream). Code: `src/game/hurt_sound.cpp`, `src/port/hurt_set.h`.
- **Character Select** (and PC Mode's select): after the roster, every usable character of the list (a card with its
  name, "Custom Character", "Plays as ...").

## Groups

| Group | Bodies | Unlock |
|---|---|---|
| Male | Rogan, G, their second looks, the six men researchers, Dr. Curien | from the start |
| Female | Sophie, the four women researchers, the zombie Sophie (Sophie's motions: the women's) | from the start |
| Creature | the Magician (colors only, see below), the human-bodied zombies whose part tree is the players' (regular / fat / buff builds) | after any Chapter 4 finish (unlocks.ini `game_cleared = 1`) |

Heads, tops and bottoms come only from bodies of the same group: their part trees match node for node, so every part
model sits on the right joint (`--charmaker-audit <regions>` prints the families; the table: the coordinator's notes).
- The researchers' lab coats and trousers are one set each: offered once.
- The four wide-waisted zombies' trousers (Burner, Bentley, Debu, Samson) are not offered with a thin torso, and Samson's not
  with the broad ones: they stood out round the waist. An older character with such a pair gets the nearest that fits
  (`charmaker::pairWorks` / `workingBottom`). Between other zombies the waist is filled (`needsWaist`).
- With the PC models Neozom, Disiprin and Debu are not offered (the 1998 files lack them); a character with one shows the
  nearest creature (`pcStandIn`).

Syndy is not in the maker. The Magician is a *special* character (`Preset::special`), not one of `bodies()`: no part of his goes to others.

## A pack's characters

A pack's own playable characters (`[character]`, docs/rigged_characters.md) can be parts too: the Body part then has two tabs, HOTD1 and the
pack's (HOTD2 for `franchise = HOTD2`). The rules are the same, but heads, tops and bottoms only go with parts of the same pack bodies.

**In the pack.** One line in a `[character]` offers it:

    creator = male | female | creature [, own bottom] [, keep belt] [, colors]

- `own bottom`: its top only goes with its own bottom (a bare belly with no cloth down to the hips).
- `keep belt`: its waist cloth is left as it is over other trousers.
- a line of its own, `creator_not = <rig>, <rig>`: tops (by their rig files' names) that its bottom does not go with.
- `colors`: the whole character only: no part of it goes to others (a boss, a body with a skeleton of its own).

Which bodies go together is not written anywhere: the rigs must have the same bones, the same rest pose, and legs and torso of the same length
(5 %). A fat body therefore only trades with fat ones.

**The cut** (src/assets/rig_mix.cpp) goes by picture, not by body part: a triangle on the hips or thighs with a picture the chest wears too (a
coat's lower half) goes with the top, the rest with the bottom. The cloth between the chest and the hips is laid into the new waistband,
trousers under a coat are kept inside it, and a head on another top gets a short sleeve of its own skin from its neck down into the collar.

HOTD1's Rogan, G and Dr. Curien wear the same cut: the wedge of trousers under their jacket is part of the hips' model, so the shader
(renderer.cpp `charHem`) gives its texels the Bottom color.

**Colors.** A glTF material's extras say what the Creator's colors do to its picture: `"creator": "cloth"` (its part's color; on a head: the
hair's), `"skin"`, `"keep"` (never: glasses, a badge), or `"texels"`: by the picture's own alpha, 255 the part's color, 254 skin, 253 painted
blood (the character's Blood), 252 never, 251 the Top color on any part (a buttoned jacket's lower half on the hips' picture)
(a face with its eyes and brows, jeans with their belt). Without it nothing is colored.

A color stays on its own garment: shoes (pictures worn mostly on the feet) never take the Bottom color, but for Sophie's red ones and a boss's bare feet; the pack marks the shirt, tie and cuffs under a jacket and gloves as kept; HOTD1's suit shirts, Sophie's blouse and stockings and Dr. Curien's shirt are kept by their places on the textures (renderer.cpp `charShirt`).

**Without the pack** the seat's own character is drawn. A preset names its parts (`pack_head = <mod>/<rig file>`), a share code starts with
`HOTD-C2-`; characters of HOTD1's bodies keep their files and codes exactly as they were.

`hotd --creator-gaps <mods folder> <arcade_regions> <out.tsv> <group or -1> <motion prefixes>` measures every pair's openings at the neck and the
waist in HOTD1's own motions.

## Files

- `characters\<file>.ini` in the settings folder, one per character: `[character]` with `name`, `body`, `head`, `top`,
  `bottom` (creature types), `height`, `build`, `head_size` (percent), `skin`, `hair`, `eye`, `top_color`,
  `bottom_color` (`#RRGGBB` or `own`), `blood` (`#RRGGBB` or `rainbow`; none: Default), `hurt` (0 Auto .. 7), `special` (`magician`). Choices only, no game data. Known keys only, typed values,
  16 KB and 256-byte lines at most; everything is checked (an unknown body: a researcher's; a part of another group:
  the body's own; sizes clamped; the name printable ASCII, 20 characters).
- **Share codes**: `HOTD-C1-` + 64 base64url characters (the online bytes + a checksum). Copy Code / Paste Code. Only
  use character files and codes from people you trust; codes are the safest way to share (choices only, never files).
- **Mods**: a folder in `mods\characters` with `mod.ini` `type = character` and one or more character `.ini` files
  (`mods\characters\example-character`). Listed read-only in the maker ("Copy to My Characters" makes it yours).

## How it is drawn (code)

`game/charmaker.{h,cpp}` (roster, file, wire bytes, share codes, library), `game/charmaker_draw.cpp`
(`Runtime::charmaker_*`: per seat the preset, each part model from its slot's source type through
`coop4_part_map`, then height about the feet, build on each part's cross-section, head size about its joint, the
colors), `game/charmaker_page.{h,cpp}` (the pages), `Gallery::setCustom` (the character in the middle; his feet stand on his shadow at any size). The colors: the renderer's
`charRecolor` (DrawItem `charMode` / `charKind` / `charSkin` / `charOther` and the two reference brightnesses: the median of the area's own texels): what a part is
(`charmaker::partKind`: clothes, bare, face, hand, chest with a neck) decides which pixels take which color;
`charmaker_colors.cpp` holds each creature's measured own colors and medians. The wounds are an area of their own (`wound`), which no color
reaches. Each part is drawn in its own creature's texture area and
colour rows (`DrawModel::charLook`, `Renderer::setAltXlat`), so parts of two creatures keep their colors in one frame.
The page: `charmaker_view.cpp` (its data), `frontend_creator.cpp` (both styles' drawing and keys), `creator_view.h` (its places),
`charmaker_thumbs.cpp` (the photographs and the blurred sky, made from the player's own files, never saved).
With no custom character every DrawItem has `charMode` 0: drawn exactly as before.

At the start of a game a seat's custom pick (Character Select number 60 + list index) becomes the seat's own
character (Rogan / G / Rogan 2 / G 2; Sophie for the Female group) for the game logic, `Runtime::charCustom` the
preset: proofs, hashes and online games see the base character.

**Online:** each PC sends its own seats' presets (a fixed 47-byte message with a version byte, once a second; older builds
ignore it); the other PCs validate them (the same checks as files and codes) and draw them. A custom character is picked
in Character Select or on the Online pages (Your Character lists them after the roster; Creature ones after the unlock).

## Limits (v1.5.0)

- Eye color: kept in the file, not drawn (the arcade / PC faces have the eyes in the face texture; no safe way to
  pick their pixels apart).
- Hats and hair come with a head (the game has no separate hat / hair models); a model pack can still replace a head.
- The opening car's seats draw the character's head, clothes and colors (`Runtime::charmaker_car`), not his Size.
- A very light color on a black texture cannot keep the whole contrast: there is little room between it and white.
