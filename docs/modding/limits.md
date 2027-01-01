# What can and cannot be modded (limits, total conversions)

[Modding Guide](../modding.md) > Limits

Mods change **what is drawn and heard** (textures, models, sounds, music, subtitles, languages) and add **weapons, arenas and
characters**. The levels' layout and routes, the creatures' behavior and the rules of the game are the game's own code and
are not data a mod can swap. A **total conversion** (a different game on this engine) therefore goes through the MIT-licensed
source: fork the repository. A scripting layer for mods is **not yet** there; if it comes, it will be a new category and a
new `format`, and the mods of today keep working.

## What you can mod

| Asset | Replace it with a mod? | How |
|---|---|---|
| Props, world pieces (both model sets) | Yes | Model pack: `models\*_o<ID>.obj / .gltf / .glb`, or `[model]` in `mod.ini` |
| Creatures and bosses | Yes, one rigid mesh per body part (each part has its own ID, the game's skeleton poses it) | Model pack, same as props. Shape, textures and colors are yours; the pivots, the animation and the hit areas stay the game's |
| Characters (AMS agents, Rogan, G, Sophie, the researchers, hostages) | Yes, per part, as the creatures | Model pack |
| One skinned mesh for a whole character (joints + weights), its own animations | **Highly Experimental**: the people and the human-bodied zombies ([rigged characters](../rigged_characters.md)); not yet the dogs, small creatures and bosses | A rig mod: `rig\<character>.glb`, or `[rig]` in `mod.ini` |
| A truly new creature type with new behavior | **No**: behavior is the game's code. The closest: re-model and re-skin an existing type (everything above); tune it with the built-in mods' settings where they exist | |
| Weapon models in a hand / pickup | Yes by ID: the Survival pickup / shop model (`pickup_model` in `weapons\weapons.ini`, any game model ID) and the models themselves. The arcade shows no gun in the hand outside VR | Model pack |
| VR hands and gun (AMS agent's right hand with the handgun `719`, Rogan's left hand `717`) | Yes, they are models like the rest (drawn through the same model path; not checked on a headset) | Model pack |
| HUD, 2D sprites (frames, bullets, torches, labels, cards, the PC's blood drops), Horde / Survival weapon icons | Yes: a PNG per piece, and `hud.ini` moves / scales / tints / hides them | `hud\<label>_<id>.png`, `hud\hud.ini` ("Custom HUDs"). Not the arcade's text (score line) |
| Textures, arcade and PC | Yes | Texture pack (`textures\`, textures.md): any size, colour rules, recolour |
| Sound effects (the PC sound bank, the 22 kHz arcade effects through their PC cue) | Yes | `sounds\cue<N>.wav / .ogg`, any rate, 16-bit or better, mono or stereo (mixed to mono) |
| Voices (the PC's `O_*.RBH` voice lines; the arcade board's voices through their PC cue) | Yes | the same: `sounds\cue<N>` (the export lists which cue is which line) |
| Music: PC CD tracks, the arcade board's songs, the menu music and the Jukebox | Yes | `music\track<NN>.ogg / .mp3 / .wav` (any length, any rate) |
| Weapon stats and sounds (Survival / Horde) | Yes | `weapons\weapons.ini` and `weapons\<weapon>_fire.wav` / `_reload.wav` (changes play: the same on every PC online) |
| Subtitles | Yes | `subtitles\<language>.txt` (docs/subtitles.md) |
| Language strings | Yes | `languages\<code>.txt` (docs/translating.md); a mod's `lang\<code>\` holds pictures with words |
| Fonts | Yes, loose files | a language's `lang.font` in `data\fonts\` (docs/translating.md) |
| UI art, menu pictures | Partly: the HUD and 2D screens ("Custom HUDs"), the splash screen ("Splash screens"), crosshairs ("Custom crosshairs"), the Typing of the Dead 0 typewriter ("The Typing of the Dead 0 back prop"). The menus' own pictures are drawn by the game | |
| Survival arenas | A separate mod kind (Survival menu: custom arenas) | docs/survival.md |
| New game logic, scripts, new levels | **No**: there is no code in a mod | |

## Limits (today)

- **No code mods yet.** A mod is pictures, models, colour rules and the settings of the built-in mods. You cannot add
  new behaviour with a script.
- **Looks and sounds only** (except `weapons\weapons.ini`). Nothing else a mod does changes the game's logic, so those mods never need to match between online players; a weapons mod must be On with the same files on every PC.
- **Sounds and music:** the arcade board's own samples are not exported (its sounds are replaced through the PC cue they map to); sound files are mixed as 16-bit mono (stereo files are mixed down) at the file's rate, played at the file's own loudness; no streaming of long sound effects (use `music\` for long audio).
- **New creature types, new levels, scripts:** not possible (the game's behavior is code); re-model, re-skin and re-sound the existing ones.
- The Ragdoll mod: every creature that dies except the bosses (the Chariot, the Hangedman, the Hermit, the Magician)
  and the gold frog (it leaps away, it does not die); the loose creatures (bats, Murrers ...) have no joints from the
  game, so their parts are joined to the nearest model (a Murrer can look a little stiff); bodies do not push living creatures (or the players' partners); a prop
  counts when it is door-sized (10+ units high, 6+ wide); the floor is
  the drawn world's (a body sliding off a ledge drops at most 8 units; without a window: flat at the creature's
  height).
- Texture packs: see the limits in [textures page](textures.md) (2D sprites not covered, the atlas size).
- Model packs: a skinned mesh is a rig mod's (../rigged_characters.md: Highly Experimental, people and human-bodied
  zombies only); in a `[model]` it comes in its bind pose; morph targets, normals and JPEG pictures are not used; `game:<id>` takes a model of the same chapter only.


## Total conversions: fork the source

When what you want to make is not data (new enemies with new behavior, new levels, new rules, a different game), it is
code, and the whole game is open: **The-House-of-the-Dead-ReWrithe** on GitHub (user TawhidI-602) under the **MIT license**.
Fork it, build it ([port.md](../port.md) and [porting.md](../porting.md) have the build steps and the project layout), change the code, and ship your build
and your own assets. The game still needs the player's own arcade ROM and 1998 PC files: never ship those, and never ship
files exported from them. Keep the MIT notice and the credits (NOTICE.md). The mods of today (this guide) keep working on a
fork unless you change the formats.
