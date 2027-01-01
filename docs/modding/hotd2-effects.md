# The HOTD2 Effects mod (built in, Experimental)

[Modding Guide](../modding.md) > Built-in mods > HOTD2 Effects

**What it is.** A mod whose code is in the game (a "gameplay" mod): you switch it on and set it in Options > Mods; its
folder `mods\gameplay\hotd2-effects\mod.ini` only supplies its texts and settings. It shows The House of the Dead 2's
death effects in HOTD1, as if they came from HOTD2. Off by default: Options > Mods > **HOTD2 Effects: On**. The other
built-in mods: [Ragdoll](ragdoll.md), [Rainbow Blood](rainbow-blood.md), [Big Head](big-head.md),
[Hermit Fly Head](hermit-head.md).

### What it does

1. **Death sink and dissolve.** In HOTD1 a dead creature lies still after its death motion and blinks for 40 frames
   (2/3 of a second), then it is gone. In HOTD2 the body stays for 120 frames (2 seconds), sinking 0.04 units a frame
   into the ground, and some kinds fade out. With the mod the body is drawn every frame (no blinking), sinks 0.04 units
   a frame and dissolves over the last third of its time. Past the game's own removal the last drawn models stay. What is
   under the ground is not drawn, and HOTD1's black shadow under the body goes as the pool comes.
2. **Blood pool.** HOTD2 spreads a pool of blood under each corpse. With the mod a pool grows under the body over 58
   frames (HOTD2's pool sequence), from when the body lies still, and goes with it. It is drawn with the game's own blood: the blood color entry and
   the texture of the blood spray, so Options > Blood Color (Red / Green / Custom) and the
   [Rainbow Blood](rainbow-blood.md) mod color it, with Arcade and PC models.
3. **Bleeding.** HOTD2's leaping and knife enemies keep bleeding after death: 5 bursts, 20 frames apart. With the mod
   every corpse bleeds 5 bursts of HOTD1's own blood spray (the same models and colors as a hit's), each from another part
   of the body, while the body stays.
4. **Fade in** (off by default). Some HOTD2 creatures fade in when they appear. With it on every creature fades in over
   20 frames (a third of a second) the first time it is drawn.

Every enemy that dies gets these effects, except the bosses, the people (researchers, hostages, Sophie, the players),
the creatures drawn without a body (bats, Murrers, rats, slugs, insects) and the bodies the [Ragdoll](ragdoll.md) mod
draws (they keep the Ragdoll mod's own fade).

**Visual only.** The mod runs after the game's frame and changes only what is drawn, like the Ragdoll mod. The game's
own logic goes on as before (its corpse time, its removal, the scores, the hit test, the random numbers), so scores,
high scores and online co-op are the same with the mod on or off (each player may have it on or off).

### Its settings

| Setting | Choices | What it does |
|---|---|---|
| Death Sink | On, Off | Dead bodies sink slowly into the ground (0.04 units a frame) |
| Dissolve | On, Off | Dead bodies dissolve over the last third of their time (Off: they vanish at the end) |
| Corpse Time | HOTD2, Arcade | How long a dead body stays: HOTD2 120 frames (2 s), Arcade 40 frames (HOTD1's blinking time) |
| Blood Pool | On, Off | A pool of blood spreads under each dead body; a smaller one under a dead slug, Murrer, bat, rat, insect or scenery frog, where it comes to the floor |
| Pool Size | Small, Normal, Large | How big the pools get (radius 4, 6 or 8.5 units; a zombie is about 16 units tall) |
| Bleeding | On, Off | Corpses bleed 5 bursts of blood, 20 frames apart |
| Fade In | Off, On | Creatures fade in over 20 frames when they first appear |

## Tutorial: switch it on and set it up

1. **Switch it on**: Options > Mods > **HOTD2 Effects: On**. Command line: `--mod hotd2-effects` (only this mod for
   this run).
2. **Set it**: open its page (**Open**). From the command line: `--mod-set hotd2-effects.time=Arcade` (the setting keys
   are `sink`, `dissolve`, `time`, `pool`, `poolsize`, `bleed`, `fadein`; the values as written on the page).
3. **Play Chapter 1**: shoot a zombie. After its death motion it sinks into the ground and dissolves over two seconds
   with a pool of blood spreading under it.
4. **Read `mods.log`**: `[HOTD2 Effects]  ON`, `kind: hotd2effects  (category: gameplay)`.

## Changing the pool's look

- **A texture mod**: the pool's ragged edge uses the blood spray's texture (the export's
  `blood-akabushu00a_<id>-c1023.png`). A [blood shape](textures.md) `<id>-c1023.blood.png` changes it (and the spray)
  and keeps Blood Color and Rainbow Blood.
- **A model mod**: the pool is the model `id = hotd2-blood-pool` (object ID `F2B100D0`): a [model pack](models.md)
  replaces it with its own flat mesh (lying in x / z, radius 1: the game scales it as it grows). Its own pictures are
  drawn as they are (they do not follow Blood Color), unless the material is a blood shape: glTF material
  `"extras": {"blood": "shape"}` draws its picture as the blood colour the player chose (Blood Color, Custom, Rainbow
  Blood) times the picture's brightness, its alpha as the picture's (a greyscale picture: white = the full blood colour).

- **Bubbles in the pool**: a second model, `id = hotd2-pool-foam`, gives the pool its foam (nothing is drawn without it;
  the game has no such model of its own). It lies in x / z with its bubbles standing up in +y and may be a loop
  (`frames =` with `frame_count =`, see [models.md](models.md) "Animated parts"). With it the pool plays HOTD2's own
  sequence: for 120 frames the pool spreads by a quarter cosine while four lumps of foam (half the model's size, each at
  another frame of the loop) draw in from the body's sides to its middle; for 30 frames it is whole, with one lump of
  foam (0.3 of the size); then for 40 frames it shrinks and fades out with its foam. The body
  begins to sink as its pool begins, and the pool outlives it, as in HOTD2. The foam keeps its picture's colors whatever the
  Blood Color (HOTD2's is white on green and on red blood). Give both models glTF `alphaMode: BLEND` so they can fade.
  The pool is then blended whole (its picture's own alpha everywhere) and drawn at HOTD2's brightness, darker than the plain pool.
  Sizes are for the Large pool (radius 8.5 units); the smaller ones scale both.

## Limits

- HOTD2's other effects are left out on purpose: HOTD1 already has its own animated hit spray, its shot flash and
  debris at the aim, and its splash and sinking for bodies that fall into water; HOTD2's animated spray pictures,
  muzzle flashes and screen blood need HOTD2's own pictures, which only a pack can bring (HUD and texture mods).
- The bosses keep their own deaths (explosions, falls) and the people their scripted scenes (a dying researcher stays to
  talk), so neither sinks.
- Experimental. A body sinking through a thin floor (a bridge, a step's edge) can show under it until it has dissolved.
- The pool lies on the world's own floor under the body: over steps and slopes, cut where the floor ends or a wall stands,
  and with a lift or platform that moves (HOTD2's own is always one flat square). A body with nothing under it leaves none.
  Where the arcade version stands a body under the ground it draws (wading in the fountain), the pool stays with the body.
- The bodies HOTD1 already sinks (a zombie falling into the water) sink as before, then the mod's sink adds to it.

Credits: HOTD2's corpse and pool timings are from the notes of **HOTD2RE by GitFist** (MIT): `Enemy_BehCorpse` (120
frames, y - 0.04 a frame) , the pool's 58-frame sequence and the 5 bleeding bursts 20 frames apart. No code was copied.
