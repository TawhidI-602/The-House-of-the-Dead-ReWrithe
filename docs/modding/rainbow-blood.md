# The Rainbow Blood mod (built in)

[Modding Guide](../modding.md) > Built-in mods > Rainbow Blood

GitHub #8. The blood cycles through the colours of the rainbow. Off by default: Options > Mods > **Rainbow Blood: On**
(or `--mod rainbow-blood`).

- **Arcade models:** everything the game draws in the blood colour (polygon palette entry 1023: the blood bursts, the
  drips, the gore, the splats on the floor and walls, the blood marks, the blood on the creatures' parts). It takes
  effect at once.
- **PC models:** the blood texels of the PC's texture pages (those that differ between `B_RED.VMC` and `B_GREEN.VMC`, the
  same texels Blood Color: Custom tints): the bursts, the gore and the wounds and faces painted on the creatures. The
  pages are made at the chapter's load, so switching the mod on or off takes effect at the next chapter start (switched
  off mid-chapter, the blood is plain red until then).
- The colour moves with the game's frames (the same picture at the same frame); in the grey (sepia) scenes the blood
  stays grey, as the game draws it.
- **The colours are the game's own rainbow** (user 2026-11-03): the 90-colour table 0xAB120 that the palette animation
  (palette_animation 0x25310) cycles on the computer screens behind Curien in Chapter 4, blended between its steps so
  any speed stays smooth (a plain hue if the table is missing). The blood entry's colour is drawn directly at the
  polygon's brightness (each channel between its colour rows 0 and 31), not as 5-bit values through the colour rows:
  the rows between are other colours and made the colour jump (the user's clip). A body's parts cycle as one colour.
- **The painted wounds (arcade, user 2026-11-03: all the blood):** they are not in the blood colour entry; they come
  from the colour rows the event scripts set by the blood colour (GGSET: a row whose red and green lists differ,
  `Runtime::bloodRows`), the rows the game's own green blood recolours. Every shade of those rows (the pale pink inside
  the wounds too) takes the rainbow per pixel in the renderer, as Blood Color: Custom recolours them (below): each
  creature's parts in one colour, each splash its own. That covers the people's and the bosses' wounds too, wherever
  they are blood rows. Their own colours that are not blood rows stay (Sophie's red jacket, the researchers' painted
  blood pools). **The Chariot** is the exception: its whole body is drawn in the blood rows (the game's own green blood
  turns all of it green), so it keeps its red (types 35 / 36). A clearly-red-pixel test (saturation 55 %+, green and
  blue alike) is the fallback for the enemies' pixels the rows do not colour.
- **Creature Blood** (the user's ideas, 2026-11-03): by default (Rainbow Cycle) the enemies' wounds cycle with the rest.
  With **Own Colour Each**, when an enemy appears it gets a colour of its own, kept for its whole life: the wounds painted on its skin, its blood
  texels (PC) and the blood on its parts. The bursts, drips, splats and gore around it cycle as above. A creature
  "appears" the first frame its body is drawn (or drawn again after 2 s away, or with another type in the same slot);
  its colour comes from its body slot and that frame, so every run gives the same colours. Enemies only: the people and
  the bosses cycle. **Off**: the wounds as the game paints them.
- **The 2D blood** (rainbow2, 2026-11-03): the stippled red hit marks over the play area when a player is hit (the
  arcade's sprites 0x28..0x2D, the PC's 0x47E..0x483: these are the "translucent red splashes" in front of an attacking
  creature: 2D, not models) by their red share (the grey under it kept), their hue moving across the screen with Each
  Splash; the PC's GAME OVER screen's blood (the sprite texels that differ between the blood sets, found once when
  first drawn with the mod on: about a second's pause). Not in the grey (sepia) scenes.
- **HUD & Crosshair** (user 2026-11-03): Crosshair: the players' sights cycle through the same rainbow, player 2 half a
  cycle after player 1, players 3 / 4 a quarter between, also with Colours: Together, so they stay apart. HUD: the
  player HUD (the bullets, the 1P / 2P frames, the torches, the score line, RELOAD, PRESS START, CONTINUE?, GAME OVER;
  not HOLD YOUR FIRE!) by each pixel's brightest channel (its shading kept), the screen's left half in player 1's
  colour, the right half in player 2's. Both: the two. The players 3 / 4 HUD of the 4P mode keeps its colours.

| Setting | Choices | What it does |
|---|---|---|
| Blood | Each Splash, Together, Off | Each Splash: every splash, drip and body part its own colour (by where it is drawn), all cycling. Together: all blood one colour at a time. Off: the blood as without the mod (the menu, the HUD and the afterimages keep their own rows) |
| Speed | Still, Slow, Normal, Fast | How fast the colours change (Normal: one cycle in 5 s, like an RGB PC's rainbow wave; Slow 10 s; Fast 2.25 s, the Chapter 4 screens' own speed) |
| Creature Blood | Rainbow Cycle, Own Colour Each, Off | Each enemy's painted wounds and blood: cycling like the splashes (default), its own colour for its whole life, or as the game paints them (the blood on its parts then cycles like the splashes) |
| HUD & Crosshair | Off, Crosshair, HUD, Both | The players' crosshairs (each player its own phase) and / or their HUD in the rainbow too (default Off) |
| Menu Color | Off, Rainbow | The main menu's blood in the rainbow too (it changes color every few seconds: the menu is drawn again each time) |
| Magician Afterimages 1 / 2 | Rainbow, Original, Red ... White | See "The Magician's afterimages" below |

While it is on it replaces the Blood Color setting's colour (also a texture pack's `blood =`); the game logic keeps the
player's setting. **Not covered:** blood painted into the textures in colours that are not blood rows (arcade: the dead
researchers' pools in Chapter 1, the people's bloody faces); the Chariot's body (kept red on purpose, above; on the PC
models its body is blood texels and cycles); Survival Mode's cut creatures drawn in another chapter's texture set (their
rows are not GGSET's: a row the chapter marks as blood may cycle there). `HOTD_CREATURE_BLOOD_TRACE=1` logs each new creature and its hue.

**Blood Color: Custom** on the arcade models (user 2026-11-03), with the mod off: the creatures' painted wounds take
the custom colour too, not only the bursts and the gore (entry 1023). The rows of the colour translation the event
scripts set by the blood colour (GGSET: a row whose red and green lists differ, `Runtime::bloodRows`) are recoloured
to it, every shade (the pale pink inside the wounds too), as the game's own green blood does; the red-pixel test above
covers what is left. The PC models' custom colour is the load-time tint of their blood texels, as before.

## The Magician's eye scar

The only "blood" on the boss Magician is the red scar over his eye, so with the mod on it cycles with the rest of the
blood (user 2026-12-23): in Chapter 4, Boss Mode, the attract mode and the Gallery. Only the scar changes, in hue only:
its own light and dark shading stays. **Creature Blood** applies to it: Rainbow Cycle (default), Own Color Each (one
color), Off (as painted). **Colors** and **Speed** as for all blood. In the grey scenes it stays grey.

- **Arcade models:** the 12 polygons in palette entry 924 on his head (`boss4_kao` 0x1C21 and its expression frames
  0x1C8E to 0x1C9F). His damaged heads have no scar.
- **PC models:** no change. The PC game paints this scar black, so there is no red to color.
- **Mod models** (a replacement head): mark the scar with `"extras": {"blood": "mark"}` on its material
  ([models](models.md) "Blood marks").
- Other blood marks of the game's own models go in the table in `src/game/blood_marks.cpp`.

## The Magician's afterimages

Rainbow Blood also colours the Magician's afterimages (Chapter 4's boss; v1.3.1, GitHub #54), one setting per phase:
**Magician Afterimages 1** (as he flies around) and **2** (his swoops and lunges). The arcade game draws them in one
polygon palette colour (entry 583) that it sets itself: blue (0xFEC0), then red (0x801F); the PC game keeps them blue
(its own textured model).

- **Rainbow** (the default): each afterimage its own colour, the next one the next, from the Chapter 4 computer screens'
  colours (palette_animation's 90-colour table 0xAB120), kept as it fades, as the creatures' own colours. Speed sets
  how far apart two afterimages' colours are.
- **Original** (the game's), Red, Orange, Yellow, Green, Cyan, Blue, Purple, Pink, White, or **any colour** as `#RRGGBB`
  (`launcher.ini`: `modset.rainbow-blood.afterimage1=#FF00FF`, or `--mod-set rainbow-blood.afterimage1=#FF00FF`).

Arcade models: the palette entry per afterimage; PC models: their texels in that colour, at their own brightness.
## Tutorial: rainbow blood with the HUD

1. **Switch it on**: Options > Mods > **Rainbow Blood: On** (or `--mod rainbow-blood`). On PC models the colors are made at the
   chapter start: switch it on before you start the chapter.
2. **Set it** on its page: Colors (Each Splash / Together), Speed, Creature Blood, **HUD & Crosshair** = Both, the Magician's
   afterimages. Command line: `--mod-set rainbow-blood.speed=Fast --mod-set rainbow-blood.hud=Both` (the keys are `colours`,
   `speed`, `creature`, `hud`, `afterimage1`, `afterimage2`, `menu`). Any afterimage color works as `#RRGGBB`:
   `--mod-set rainbow-blood.afterimage1=#FF00FF`.
3. **Play Chapter 1**: shoot a zombie: the blood cycles through the colors; the bullets, torches and sights follow when HUD &
   Crosshair is on.
4. **Read `mods.log`**: `[Rainbow Blood]  ON`, `changes:  the game's own code mod "rainbowblood"`. A **HUD mod** of your own keeps
   the rainbow too if you draw its player pieces as a grey ramp ([hud](hud.md) "HUD colors").

Texts and settings come from `mods\gameplay\rainbow-blood\mod.ini` (an update puts the shipped file back: copy the folder under another name to keep changes). Pictures for checking: `tools\cosmods_shots.ps1`.
