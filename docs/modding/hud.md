# Custom HUDs

[Modding Guide](../modding.md) > HUD

**What it changes.** A mod's `hud\` folder replaces, moves, scales, tints or hides the 2D pieces the game draws: the player frames (1P / 2P),
the bullets, the torches (lives), RELOAD, PRESS START, CONTINUE, GAME OVER, the hit marks, the cards and titles, and
(Horde / Survival) the weapon icons and the bullet row. Both model sources: the arcade HUD and the PC HUD. Crosshairs
have their own folder ("Custom crosshairs"). A piece with no file stays the game's own. **Visual only**: nothing in a HUD
mod reads or changes the game, so scores, high scores, rounds and online co-op are the same with it On or Off, and each
player may use their own.

## Where the files go

```
hud\
    hud.ini                 optional: where / how big / what color (below)
    <label>_<id>.png        one piece, any size (drawn in the original's place and box; keep its shape)
    arcade\  pc\            optional: pictures for one model source only (before the plain ones in hud\)
```

A picture's alpha is drawn as it is: soft edges, a flame's haze or smoke at any alpha from 1 to 254 blend over the game
behind them (both model sources; nothing is cut at half alpha).

### The id

**The id** is the last part of the file name, after the last `_` (the label before it is free text; `bullets_s010.png`,
`s010.png`):

| Id | What | Drawn by |
|---|---|---|
| `s<hex>` | an arcade sprite (the game's sprite table; `s00e` / `s00f` the 1P / 2P frames, `s010` the bullets, `s014` the torch base, `s0a8`..`s0c5` the torches, `s036` RELOAD, `s040` PRESS START, `s113` CONTINUE?, `s028`..`s02d` the hit marks) | arcade models and PC models (the PC's picture of the same sprite) |
| `p<hex>` | a PC sprite (SPR.RBH): the PC's own pieces no arcade sprite maps to, such as its score digits and labels | PC models only (low resolution: the PC's 2D is a 640 x 480 picture) |
| `w<n>` | the icon of weapon `n` in Horde / Survival: `w0` handgun, `w1` SMG, `w2` rifle, `w3` double pistols, `w4` shotgun, `w5` Magician's Hand (a 3D model in the game; the picture is drawn instead; `hide = yes` removes it) | both |
| `bar<0-3>` | the bosses' life bar as one piece (instead of its sprites `s105`, `s0e4` .. `s104`): `bar0` the frame, `bar1` the life left, `bar2` the life lost, `bar3` the life just lost (it runs down slowly behind the hits). `bar0` and `bar1` switch it on; in `hud.ini` `[bar0]`: `size = w, h` (arcade pixels of 496 x 384), `inset = left, top, right, bottom` (its inside, in the picture's own pixels), `x`, `y` | both |

### Export the originals

**Export the originals** to start from: `hotd --export-hud <folder>` (the sprites alone, quick) or `hotd --export-all <folder>` writes every 2D sprite from your own game files to
`<folder>\hud\arcade\` and `<folder>\hud\pc\` (`--export-hud`: `<folder>\arcade\` and `<folder>\pc\`) with the id in the name, and `hud_index.tsv` lists them (ids, sizes).
Edit a PNG, put it into your mod's `hud\`. Never share the exported PNGs (they are the game's); share what you drew.

### hud.ini

**hud.ini** (optional) styles any id, with or without a picture of yours (without one: the game's own art restyled):

```
[s010]            ; the bullets
x = 6             ; move right (pixels of the arcade's 496 x 384 screen; y: down)
y = -4
scale = 1.25      ; about the piece's middle
tint = #6BFF8C    ; multiplies the colors
hide = no
anchor = left     ; left | right | center: stick to that window edge in a wide window (default: as the game places it)
recolor = player  ; auto (default) | player | blood | none: follow the game's HUD colors / the Blood Color (below)
spacing = 18.6    ; a repeated piece's copies this many pixels apart (below; 0 = as the game places them)
outline = 2       ; a black edge this many of your picture's pixels wide round its ink (0 to 16; 0 = none)
```

**The menus' logo.** `p0d3` (the 1998 PC title menu: your picture, 640 x 480, is drawn over the mansion without the
game's logo) and `p0d4` (the Remake menu's logo alone, 645 x 340) take a mod's picture too. The title screen's logo is
`s027` with the words `s026` over it.

**spacing** re-spaces the copies of a repeated piece (the bullets `s010`, the torches `s0a8`..`s0c5` and their bases
`s014`): the game draws every copy with one sprite, at its own distance (bullets 16 pixels, torches 31). Per player
side, the copy nearest the screen edge stays where it is (player 1: the leftmost, player 2: the rightmost) and the others
follow it `spacing` pixels apart, along their row. The torches' frames are separate ids, so give each torch id (and the
base) the same `spacing`. The value is in the arcade's pixels (496 wide; the PC models scale it).

**outline** lays a black edge under your picture, this many of the picture's own pixels wide round its ink and as opaque
as the ink it surrounds. The picture keeps its size, so leave that much clear margin. Use it for thin light letters that
must stay readable over a bright scene, such as a results screen's words over the researchers' white coats.

### HUD colors

**HUD colors.** A replaced piece keeps following the game's HUD coloring. Each seat has its own sprite (`s00e` is player 1's
frame, `s00f` player 2's; players 3 / 4 are drawn from player 2's through their green / yellow ramp, and Rogan / G keep their
own look in either seat), so draw each player's picture in that player's colors. **Rainbow Blood's HUD option** (HUD & Crosshair:
HUD / Both) colors the player pieces (frames, torches, torch base) by the picture's brightest channel, so draw those as a
grey / white shade ramp: with `recolor = auto` (the default, on for the pieces the original colors) or `recolor = player`
your PNG goes through the rainbow exactly as the original. To color only part of a picture, add a mask next to it,
`<label>_<id>.mask.png` (white = the player-colored pixels, the rest is drawn as it is); `recolor = none` turns it off.
Other pieces (bullets, RELOAD, cards) are drawn as you made them.

**Blood pieces.** `recolor = blood` draws a piece's red in the **Blood Color**: the game's Red / Green / Blue / Purple
setting, the custom color and Rainbow Blood (its wave across the screen, as the game's own hit marks). Each pixel's red
share (its red over its larger other channel) takes the color; grey, white and other colors stay. Draw the blood red
(Red draws it exactly as made). Use it for the hit marks (`s028`..`s02d`, `s271`..`s275`).

**The grey look.** With the PC models the game's 2D turns brown while the picture is grey (a chapter's start, a
hostage's death); a replaced piece follows it through the same BROWN.PAL. **Four players:** players 3 / 4's pieces
use your pictures with the same `scale`, `x`, `y` and `spacing` as players 1 / 2's, and player 2's blue hit notice
in the 4-player mode is your mark picture in blue. Their "3P" / "4P" labels are your "2P" (`s00f`) with the
countdown's digit (`s117` / `s118`) in front: give those digits a picture and the labels use it.

An unknown section, key or value, a file with no id and a broken PNG are skipped and written to mods.log with the
mod's name (the Mods page shows them too), never an error; the rest of the mod still works. Pieces under the 3D picture (a few cards)
stay the game's; a replaced piece is drawn over the 2D layer, sharp at any window size. **Not covered yet**: the
arcade's text (its score line is the game's tile font), the menus' own pictures, the 4:3 "Widen 2D screens" stretch of a
replaced card, and 3D pieces. See `mods\hud\example-hud\` (off by default: tints and scales the bullets, frames and
RELOAD; no art of the game's in it).
## Tutorial 1: restyle the HUD with text only

This is the five-minute mod of the [Modding Guide](../modding.md): `mods\hud\my-first-mod\hud\hud.ini` with

```
[s010]
tint = #6BFF8C
```

makes the bullets green (a `hud.ini` restyles the game's own pictures; no PNG needed). Start Chapter 1: the row of bullets at
the lower left is green. Remove the folder (or switch the mod Off) and it is red again.

## Tutorial 2: draw your own bullets

Goal: replace the bullet picture itself.

1. **Export the sprites** (your own files): `bin\hotd.exe --export-hud C:\work\hud`. `C:\work\hud\arcade\bullets_s010.png`
   (16 x 32) is the arcade's bullet; `C:\work\hud\hud_index.tsv` lists every sprite with its ID and size.
2. **Make the mod folder** `mods\hud\my-hud\hud\` and copy `bullets_s010.png` there.
3. **Edit** the picture (keep its shape: it is drawn in the original's place and box). Any size is fine; it is drawn sharp
   at any window size.
4. **Start the game** (the mod is On). In Chapter 1 your picture is the bullet, both with arcade and PC models.
5. **Read `mods.log`**: under `[my-hud]  ON`: `changes:  hud\bullets_s010.png`.

Add `hud\hud.ini` for position, scale, tint, hide and window-edge anchoring of any ID, with or without your own picture.

## Troubleshooting

| `mods.log` says | Meaning |
|---|---|
| a file with no id | The last part of the name after `_` is not `s<hex>`, `p<hex>`, `w<n>` or `bar<0-3>`. |
| `hud.ini line N: ...` | An unknown section, key or value in `hud.ini`: skipped, the rest works. |
| a broken PNG | Skipped; the game's own piece is drawn. |
| the piece does not change | A piece under the 3D picture (a few cards) stays the game's; or the id is the other model source's (`s` works on both, `p` on PC models only). |
