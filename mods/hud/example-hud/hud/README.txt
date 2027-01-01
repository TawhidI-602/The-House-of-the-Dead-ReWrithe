Example: Custom HUD
===================

This folder is a HUD mod. Nothing of the game's art is in it (the pictures are Sega's: they stay in your own game
files); hud.ini only tints and scales the game's own pieces.

To draw your own HUD:
  1. Export the game's sprites from YOUR game files:   hotd --export-hud <folder>   (or --export-all)
     The HUD pictures are in <folder>\hud\arcade\ and <folder>\hud\pc\ (hud_index.tsv lists them).
  2. Edit a PNG in any image program (any size; keep the shape: it is drawn in the original's place and box). Keep the
     file's name or at least its ending: <anything>_<id>.png, the id (s00e, p01a3, ...) is what the game reads.
  3. Put it into this mod's hud\ folder (hud\arcade\ or hud\pc\ for a picture meant for one model source only).
     A piece with no PNG stays the game's own. Never share the exported PNGs: only what you drew yourself.
  4. Move, scale, hide or tint pieces in hud.ini. Turn the mod on in Options > Mods.

Full guide: docs/modding.md, "Custom HUDs".
