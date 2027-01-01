# Online co-op, load order and conflicts

[Modding Guide](../modding.md) > Online and load order

## Who has to match online

Mods are per PC: nothing is sent online and each player may use their own. The exceptions are the mods that change **play**
or are **shared**:

| Mod kind | Must match online? | Why |
|---|---|---|
| Textures, models, rigs, sounds, music, HUD, crosshairs, splash, subtitles, languages, fonts, TotD0 prop | No (each PC sees and hears its own) | Drawing and sound only; nothing reads them |
| Built-in mods (Ragdoll, Rainbow Blood, Big Head, Hermit Fly Head) | No | They change only what is drawn |
| **Weapons** (`weapons\weapons.ini`, its sounds) | **Yes: On with the same files on every PC** | Damage, magazine and speed are game logic (the Mods page says "Same files on every PC") |
| **Maps** (custom Survival arenas) | **Yes: the same arena mods On on every PC** | The arena is sent by its place in the list |
| Characters | No: each PC sends its seats' presets, the others validate and draw them | Choices only, checked like files and codes |
| Packs | Count as their members | A `weapons\` member must match like any weapons mod |

## Priority

Options > Mods lists the mods that are On by priority; **Move Up / Move Down** change it. Where two mods change the same
file or ID (a texture, a model, a sound), the higher one wins, and `mods.log` names the winner. What it does not replace
falls to the next mod, then to the game: **Mods Off = the original game**, byte for byte. A pack has one place in the order;
its members follow `order =` of `pack.ini`, else category by category.

## Same name (the same ID)

A mod's ID is its folder name. If two folders have the same ID the one found first is used and the other is ignored
(`--mods-dir`, then `mods\`, then `data\mods\`, then the settings folder's `mods\`). Inside `mods\` one name is used once over all
category folders. See [the mods folder](mods-folder.md).

## Conflicts you can see

| Where | What |
|---|---|
| `mods.log` | `CONFLICT: <thing>: <A> wins (priority)` |
| Options > Mods | a mod with a problem is marked `(!)` |
| A mod's own page | Priority, what it Contains, Online play ("This PC only" or "Same files on every PC") |
