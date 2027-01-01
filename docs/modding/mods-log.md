# mods.log and crash reports

[Modding Guide](../modding.md) > mods.log

**What it is.** The game's own report on your mods. It is the first thing to read when a mod does nothing, and the
last line of every tutorial in this guide.

The game writes **`mods.log`** in the settings folder (next to `hotd.log`; the run before is kept as `mods.prev.log`;
Options > Mods > **Open Mods Log**), in the way of GTA San Andreas' modloader. For every mod: its name, folder, kind (and
category), `format`, On / off, **every file it replaces or adds** (by the ID it overrides), and **every problem with it, by
the mod's name and file**: a category folder the game does not know, a file it does not use, a `mod.ini` line or key it
does not understand, a picture / model / sound that fails to load (the game's own is used instead and it carries on), two
mods changing the same thing (the log says which one wins). The `languages\` files are listed the same way. The last line is
a summary: `Summary: N mods, M problems, K notes`. Nothing unknown is ever silently skipped and nothing unknown can crash the game; on the Mods
page a mod with a problem is flagged `!` in the list and its panel shows the first problem line.

**`INFO:` lines are notes, not problems.** They tell you what the game did on purpose: a rigged character's match report (which
bones became which roles, the size, the clip a motion plays, the neck corners that were blended). They are listed under
their mod (or under `Other notes:`), counted in `K notes` and never in `M problems`, and they do not flag the mod with `!` on the
Mods page. Everything else is a `PROBLEM:`: a warning, an unknown file or key, a missing file, a failure, a refusal, a limit, a
bad override in a rig's match. A line the game cannot tell apart is kept as a problem.

If the game crashes, its crash report (`crash-*.txt` in the settings folder) names the mod whose file it loaded last and says
to try turning that mod off. (Tracked while files are loaded, not while they are drawn.)

## Where it is

`mods.log` is in the settings folder (next to `launcher.ini` and `hotd.log`; in the portable package: `settings\`).
The run before is `mods.prev.log`. **Options > Mods > Open Mods Log** opens it (desktop builds).

## What it looks like

```
The House of the Dead: ReWrithe mods log (docs/modding.md "The mods log")
The first On mod has the highest priority: where two mods change the same thing, it wins.

[My Textures]  ON
  folder:   C:\Games\HOTD ReWrithe\mods\textures\my-textures
  kind:     textures  (category: textures)
  format:   1  (no mod.ini: the category decides)
  changes:  texture p0517  <- world_p0517.png
  PROBLEM:  notes.xyz: not something this game version uses (ignored; folders: textures, models, sounds, music, weapons, subtitles, hud, rig)

Summary: 1 mod, 1 problem, 0 notes
```

Each mod block shows its name and ON / off, its folder, its kind and category, its `format`, author and version when
given, **`changes:` lines (what it replaces or adds, by ID)** and `PROBLEM:` lines. A pack lists its members. The
`languages\` files follow, each with its code, name, number of texts and its first bad line. The last line is
`Summary: N mods, M problems, K notes`.

## Reading it: the common lines

| Line | What to do |
|---|---|
| `changes: texture <id> <- <file>` | Working: this picture replaces that texture. |
| `changes: model <id> <- <file>`, `sound cue<N> <- <file>`, `music track<NN> <- <file>`, ... | Working, same idea for each kind. |
| `not something this game version uses (ignored; folders: ...)` | A folder or file the game does not read. Check the spelling of the folder (`textures`, `models`, `sounds`, `music`, `weapons`, `hud`, `subtitles`, `rig`). |
| `not a file this folder uses (...; ignored)` | A file in the right folder with a name or type that kind does not use. |
| `... (model 5E6 left as it is)` | The model file could not be read (the line says why); the game's own model is drawn. |
| `file = ...: outside the mod's folder (refused)` | A `[model]` or `[rig]` path that leaves the mod's folder. Move the file into the folder. |
| `mod.ini line N: ...` | A `mod.ini` line the game does not understand ([mod.ini reference](mod-ini.md)). |
| `CONFLICT: <thing>: <A> wins (priority), <B> is not used for it` | Two On mods change the same thing: the higher one on the Mods page wins. Move one up or turn one off. |
| `changes:  (nothing found: no textures, models, sounds, music, weapons or code)` | The folder holds none of the folders the game reads: check the names. |
| `rules:    held off: conflicts with X (higher on the list)` | Two On mods name each other in `conflicts =` ([mod.ini](mod-ini.md) "Compatibility"): the lower one is off until you press **Use Both** on its panel. |
| `rules:    requires X: it is off` / `requires X: not installed` | The mod's `requires =` names a mod that is off or missing. |
| `rules:    not loaded: needs game version X or newer` | The mod's `game =` is newer than this game. |
| `uses:     hotd2-effects = on` | A pack switches one of the game's own mods while it is on ([packs](packs.md) "Using the game's own mods"). |

The same `CONFLICT:` pairs are counted on the Mods page: the mod's panel says **Overrides X (12 shared)** (it wins them) or
**Overridden by X (3 shared)** (X wins them), with a **Move Above X** / **Move Below X** button, and the list marks the mod
**N conflicts**.

A mod with a problem is flagged `!` in the Mods page's list and its panel shows the first problem line (the log has all of them). Every kind's page has its
own troubleshooting table.

## Crash reports

If the game crashes, it writes `crash-<time>.txt` in the settings folder. It names the mod whose file the game loaded
last and says to try turning that mod off. The mod is tracked while its files are loaded (a picture, a model, a sound),
not while they are drawn, so a crash during play is named only if it came right after a load. To check: turn the named
mod Off, or start with `--no-mods`; if the game then runs, it was a mod. Please report it with the mod and the log.

## Tutorial: find a problem

1. Make a broken mod: copy `mods\textures\my-textures` to `mods\textures\broken-mod` and add a file `notes.xyz` to it.
2. Start the game and open **Options > Mods > Open Mods Log**. Both mods change texture `p0520`, and one has a stray file:

   ```
   [broken-mod]  ON
     ...
     changes:  texture p0520  <- world_p0520.png
     PROBLEM:  notes.xyz: not something this game version uses (ignored; folders: textures, models, sounds, music, weapons, subtitles, hud, rig)

   Conflicts (two On mods change the same thing):
     CONFLICT: texture p0520: broken-mod wins (priority), my-textures is not used for it
   ...
   Summary: 28 mods, 2 problems, 40 notes
   ```

3. Fix it: delete `notes.xyz`; on the Mods page turn one of the two textures mods Off or use **Move Up** to make the one you want
   win. Start again: the problem lines are gone and `Summary:` has fewer problems.
4. On the Mods page a mod with a problem is flagged `!` in the list and its panel shows the first problem line.
