# The Hermit Fly Head Mod (built in)

[Modding Guide](../modding.md) > Built-in mods > Hermit Fly Head

User 2026-11-09. The Hermit (the Chapter 3 boss) wears the game's own unused second head: model `boss31_kao` 0x1AC6
in the arcade's chapter 3 models, two big glowing red eyes and a scaly top (../cut_content.md), in place of the
eight-eyed head it uses (`boss3_kao` 0x1AD9). Off by default: Options > Mods > **Hermit Fly Head Mod: On** (or
`--mod hermit-head`). No settings.

- Nothing is made or edited: the head is the game's own model with its own textures (texture area 11, the Hermit's)
  and the colour rows the fight sets. Both heads have the same size and pivot, so it sits where the old one did; the
  fangs (`boss3_syo*`), the hit flash and Big Head work on it as on the old head.
- **Arcade models only.** The 1998 PC files have no 0x1AC6 (and no other second head), so with the PC models the
  Hermit keeps the PC's head; the mod changes nothing there.
- Draw only: `GameView::addModel` draws 0x1AC6 for 0x1AD9 when the mod is on and the model source has it. Hit
  detection, the weak point, the scores and online co-op are the game's own.
## Tutorial: the unused head

1. **Switch it on**: Options > Mods > **Hermit Fly Head Mod: On** (or `--mod hermit-head`). It has no settings.
2. **Play with the arcade models** (Options > Video > Models: Arcade) to Chapter 3's boss: the Hermit wears the unused head with
   two big red eyes. With the PC models nothing changes (the 1998 PC files have no such head).
3. **Read `mods.log`**: `[Hermit Fly Head Mod]  ON`, `changes:  the game's own code mod "hermithead"`.
