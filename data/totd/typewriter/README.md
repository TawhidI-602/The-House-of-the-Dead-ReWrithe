# The Typing of the Dead 0's typewriter

An old-fashioned typewriter strapped on each player's back in the cut-scenes, only while The Typing of the Dead 0 is
the running mode (src/game/typewriter.cpp; draw only, never in play, never in the other modes).

- Model: **"Low Poly Typewriter" by Jerd** (OpenGameArt, 2019), **CC0 1.0**, https://opengameart.org/content/low-poly-typewriter
- Files: `typewriter.obj` / `typewriter.mtl` (the game's copy, 1,756 triangles, flat colors; near-black iron, ivory keys), `license.txt` (source, license, our changes).
- Changes: the original's computer monitor and its neck removed, recolored (near-black iron, ivory keys), recentered.
- Look: the game bakes the satin-black look at load from the geometry and the .mtl's values (>= 0.3 = keys: dark rims, ivory tops; < 0.23 = the near-black case; between = the steel-grey basket, rail and knobs), with dark / darker patches and soft highlight bands (src/game/typewriter_look.h).
- Switch: Options > Gameplay > Typing of the Dead 0 > Typewriter in Cut-scenes (On by default).
- Replace it: put your own `typewriter.obj` (+ `.mtl`, `Kd` colors only; the arcade models' color table shows base values
  under about 0.35 as black or blue, so keep them above that) in a mod's `data/totd/typewriter/`.
