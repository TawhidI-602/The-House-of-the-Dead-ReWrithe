# For developers (how mods work in the code)

[Modding Guide](../modding.md) > For developers

Notes on the code behind the mods, for people changing the game itself. Players do not need this page.

- `src/assets/mods.*`: `findModPacks` reads every folder's `mod.ini` (`type`, `default`, `depth` with
  `parseModDepth`, `[settings]` with `parseModSetting`); `findMods` adds the built-in Ragdoll manifest when no folder
  has `type = ragdoll`. `TexturePacks::build` fills `StageReplacements::modelDepth` (model key -> depth mode, by
  `modDepthFor`: a custom model's pack, or the pack whose picture / colour rule a model's polygons draw); the renderer
  copies it to `GpuStage::modelDepth` and `Renderer::draw` sets each such item's `uKeyless` / `uHybrid` (render/renderer.cpp).
  `hotd --mods-test` checks it (`modDepthTest`: a small stage with a custom model, depth auto / buffer / sort).
- Model packs (modelpacks, 2026-11-09): `findModPacks` reads `[model]` sections into `ModPack::modelRepls`
  (`parseModelLine`; a section without id / file, or with a missing file, is left out with its line number).
  `TexturePacks::build` turns each into `StageReplacements::models[id]` (the same path as the `models\<label>_o<id>.obj`
  files, which act as entries without a transform): `readModelFile` (OBJ: `readObj`; glTF / GLB:
  `assets/model_import.cpp` `readGltf`, our own JSON / glTF reader), scale, `importRotation`, offset; `game:<id>`
  copies that model's meshes (preferred variant) with their own textures. The renderer draws a replaced model's
  vertices instead of its meshes (render/renderer.cpp `upload`, `replModels`); nothing in the game reads them.
  `hotd --mods-test`'s `modelPackTest` (9 checks): OBJ / glTF (data: URI and .bin) / GLB and the transform on a small
  stage, `game:<id>`, `models = arcade` skipped on the PC models, and 13 malformed files / lines that must leave their
  model alone (bad face index, bad vertex, empty OBJ, truncated / non-JSON / version 1 glTF, an accessor past its
  bufferView, a buffer outside the folder, a broken GLB chunk, random bytes, a missing `game:` model, a file outside
  the folder, a missing file). Determinism: the Chapter 1 runs (`--frames 40000 --autofire --mute --lives-kept 1`,
  PC and `--models arcade`) give the same runtime and score with `--mod example-model` as with `--no-mods`, headless
  and with `--render`. Pictures: `--render --shot-at 900` with `--mod example-model` / `--no-mods` (both model sets).
- `src/main.cpp` `applyMods`: the On list (launcher.ini / `--mod`), texture packs to the renderer (`texturePacks()`), the
  Ragdoll mod's on / off and settings to `game::ragdollConfigure`. `modsRows` / `modSettingsPage` build the Mods page
  and each mod's Settings page (`game::Frontend::Extra` rows: both menu styles draw them, text through the lang lookup).
- cosmods: `findMods` also adds the Rainbow Blood / Big Head manifests (`builtinCosmetic`) when no folder has `type =
  rainbowblood` / `bighead`; `applyMods` hands them to `game::rainbowBloodConfigure` / `game::bigHeadConfigure`
  (src/game/cosmods.*). Rainbow Blood is a renderer colour: `RenderOptions::rainbow` / `rainbowPhase` (set by
  `GameView` each frame), the vertex shader's `uRainbow` (arcade: `pal == 1023` gets the hue; per item from `uOffset`
  or one for all), the fragment shader's PC branch (texels of alpha `kRainbowAlpha` 250 times the hue). The PC pages
  are marked at the load: `GameView::prepare` gives the PC source `kBloodCustom | kBloodRainbow | 0xFFFFFF` (the custom
  path in white, `pc_loader.cpp` sets the marked texels' alpha). Big Head: `bigHeadFrame` at the end of
  `Runtime::frame` (after the Ragdoll mod and the actor swap): each draw with `DrawModel::part` whose part or an
  ancestor (BodyPart +0x20) has class 1 (the part role table 0x1184E0, byte 3) is scaled about that head's pivot (the
  head draw's translation; shadows their own). The Chariot and the Hermit draw their parts through their own hooks
  (0x9A040 / 0x9A280, 0x87560), never body_part_draw_hook: `DrawModel::bossPart` holds those parts (`part` stays 0, so
  the Ragdoll mod leaves the bosses alone). The Gallery (`Gallery::draw`, `bigHeadTypeOn`) scales its placements the
  same way. With both off nothing changes (no draw-list pass, `uRainbow` 0).
  Creature Blood: `creatureBloodFrame` (after `bigHeadFrame`) keeps a hue per enemy body (first drawn frame, a hash of
  the body address and the frame); `GameView` puts `creatureBloodHue(body)` in `DrawItem::bloodHue` -> the per-item
  `uBodyHue` (vertex: the item's hue instead of the cycling one; fragment, arcade: `woundTint` on the colour after the
  monitor curve). rainbow2: `RenderOptions::bloodRowMask` (the view, from `Runtime::bloodRows`) -> the fragment
  shader's `uBloodRows`: a pixel whose base colour row is a blood row gets that row's grey (lowest channel at this
  brightness) plus its colour share in `vRainbow`; `woundTint` only where not all three channels were blood rows.
  `uBodyHue` 4..5 (people, bosses): blood rows, no `woundTint`; 6..7 (Creature Blood Off, the Chariot:
  `creatureBloodKeepsRows`): neither. The 2D: `Runtime::cellHud` (sprites.cpp: 1 a per-player HUD sprite, 2 a hit
  mark), `Hud::rainbow2D` (arcade: those cells composed alone, the picture's matching pixels recoloured),
  `PcSprites::setTint` / `setBloodTexelTint` (PC); the sights: the HUD shader's `uTint`; the colour on the CPU:
  `game::rainbowColour` (the same table and phase).
- `src/game/ragdoll.*`: the Ragdoll mod. `Runtime::ragdoll_frame` runs at the end of `Runtime::frame` (after the
  camera is known) and only reads the address space; it changes `drawList` / `skinDraws`. `DrawModel::part` (set by
  `body_part_draw_hook` and kept for the part's shadow) tells it which part drew each model. A netplay rollback's
  re-run of frames already stepped only draws (no second step). `HOTD_RAGDOLL_TRACE=1` logs the ragdolls and the
  shots that hit them; `HOTD_RAGDOLL_AIM=N` (pictures only: it changes the play) makes `--autofire` shoot the dead
  bodies on the screen. ragall: `HOTD_RAGDOLL_KINDS=1` logs every drawn creature's routine / state changes (type,
  routine, parts) to find a kind's death; `Ragdolls::dying` lists the death routines and the death states (kind 70,
  frogs, bats, kind 65 through their state tables), `looseCreature` the routines of the creatures drawn by their task.
- ipolish: `GameView` (game/view.cpp) builds `RagdollWalls` at every chapter load (the world's placements) and keeps
  the door-sized models' triangles (`propWalls_`); each drawn frame those the game drew with `body == 0` are added past
  the world's objects (`staticWalls_`) as active walls. `Ragdolls::collideBodies` pushes bodies apart before the steps;
  the trace's `bodies N` counts the frames a ragdoll was pushed.

## Texture packs (code)

- `src/assets/mods.*`: finds packs and reads `mod.ini`, gives textures their IDs (`listStageTextures`), handles the
  export, and builds `TexturePacks::build` (the pictures for a stage, the reference images, the colour-only virtual keys,
  and the OBJ models).
- `src/render/renderer.cpp`: `uploadReplacements` packs the pictures into an atlas, with a 512 x 517 RGBA16UI map per
  texture set from shader key to atlas place, plus a reference map. `replEntry` and `replSample` in the fragment
  shader do the lookup. Arcade keys are worked out from the polygon's texture rectangle, and the PC key is the page
  layer. Colour-only and model pictures use virtual keys carried in `Vertex::lodCoef` bits 5-15.
- `src/util/recolour.*`: the one recolour helper, shared with the 4-player colours.
- Netplay: packs are visual only. Nothing in the runtime reads them.
