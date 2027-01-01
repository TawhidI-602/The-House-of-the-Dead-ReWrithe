# The Big Head mod (built in)

[Modding Guide](../modding.md) > Built-in mods > Big Head

GitHub #10. The classic cheat: the creatures' heads drawn big. Off by default: Options > Mods > **Big Head: On** (or
`--mod big-head`). Works the same with the arcade and the PC models, at once.

- The head is the body part the game turns to look at things (part class 1 in the creatures' part role table). It and
  everything under it in the part tree (jaw, hair, hats) are scaled about the neck joint; their shadows too.
- **Hit detection is the game's own and does not change:** a big head is hit where the normal head would be (bigger
  hit areas would change the game's logic, the scores and online co-op; mods are visual only).
- **Bosses** (setting Bosses, On by default): each boss's head part grows like the others': the Chariot (its skull, with
  and without the armour), the Hangedman's fly-by and fight, the Hermit, the Magician. Their weak points stay where they
  are. Off: the bosses keep their size.
- **People** (setting Heads: Everyone, the default): Rogan and G in the cut-scenes, Sophie, the researchers, Curien.
  Heads: Enemies: the creatures only.
- Not scaled: the heads the game throws when it blows one off (they are their own models, no longer on the body), the
  dead researchers lying in the opening scenes (scene models, not bodies), creatures drawn without a body (bats,
  Murrers, rats).

| Setting | Choices | What it does |
|---|---|---|
| Head Size | 1.5x, 2x, 3x | How big the heads are |
| Heads | Enemies, Everyone (default) | Everyone: the people too |
| Bosses | On, Off | The bosses' heads too |

Both mods' texts and settings come from `mods\gameplay\rainbow-blood\mod.ini` and `mods\gameplay\big-head\mod.ini` (an update puts the shipped files back: copy the folder under another name to keep changes; the game
has the same built-in values without them). Pictures for checking: `tools\cosmods_shots.ps1` (Chapter 1 offscreen, no
mods / each mod / both, arcade and PC models).
## Tutorial: huge heads

1. **Switch it on**: Options > Mods > **Big Head: On** (or `--mod big-head`).
2. **Set it**: Head Size 1.5x / 2x / 3x, Heads Enemies / Everyone, Bosses On / Off. Command line:
   `--mod big-head --mod-set big-head.size=3x --mod-set big-head.who=Everyone` (keys `size`, `who`, `bosses`).
3. **Play Chapter 1**: the zombies' heads are three times as big (in the cut-scenes Rogan and G too); a shot still hits where the
   head really is.
4. **Read `mods.log`**: `[Big Head]  ON`, `changes:  the game's own code mod "bighead"`.
