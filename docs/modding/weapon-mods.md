# Weapons (Survival and Horde)

[Modding Guide](../modding.md) > Weapons

**What it changes.** The guns of **Survival and Horde**: magazine, reload, fire rate, damage, pellets, price, drop
weight, the pickup model and the sounds. The arcade and PC story chapters use the handgun and are not changed.
**How the game uses it.** `weapons\weapons.ini` of the highest enabled mod replaces the game's `data\weapons.ini` at
the start of the game (same keys; full list below and in [docs/weapons.md](../weapons.md)); `weapons\<name>.wav` files
replace the weapon sounds. **This is the one kind of mod that changes how the game plays**: it must be On with the same
files on **every PC** in online co-op.

## Where the files go

```
mods\weapons\<mod>\
    mod.ini                       optional
    weapons\weapons.ini           the keys you change (a key left out keeps the built-in value)
    weapons\<fire_sound>.wav      e.g. smg_fire.wav   the weapon's shot
    weapons\<reload_sound>.wav    e.g. smg_reload.wav  its reload
```

Sections: `[options]`, `[pistol]`, `[smg]`, `[rifle]`, `[dual]`, `[shotgun]`, `[hand]` (the Magician's Hand).

| Key | Meaning |
|---|---|
| `name` | The name on the shop sign and HUD |
| `magazine`, `reserve_magazines` | Rounds in the magazine, and spare magazines |
| `reload_frames`, `reload_per_round` | Reload time in frames (about 57.5 a second); `reload_per_round = 1`: shell by shell |
| `fire_period`, `burst` | Held trigger: a shot every N frames; a pull from a pad / light gun: N shots |
| `damage` | Percent of the handgun's hit |
| `dual`, `pellets`, `spread`, `range` | Second gun offset; shotgun pellets, their spread and range |
| `area`, `projectile`, `keep_empty` | The Hand's explosion radius, fireball flight, and "stays held when empty" |
| `model`, `pickup_model`, `scale` | The model in the shop and as a pickup (any game model ID in hex) and its size |
| `fire_sound`, `reload_sound` | The names of `weapons\<name>.wav` |
| `fire_standin_*`, `fire_game_cue`, `fire_volume`, `reload_standin_speed` | The stand-in sound used until your file exists, and the volume |
| `price`, `drop_weight`, `auto_rank` | Shop price (0: not sold), how often it drops, the light guns' auto-best order |

`hotd` ships `data\weapons.ini` with every key and a comment: copy it into your mod's `weapons\` folder and edit it.

## Tutorial: a cheaper SMG with a bigger magazine

Goal: change one weapon in Survival and see it. Only a text editor is needed.

1. **Copy the original table**: `data\weapons.ini` in the game folder lists every weapon and key with comments. You only
   need the lines you change.
2. **Make the mod folder** `mods\weapons\my-guns\weapons\` and in it a text file `weapons.ini`:

   ```ini
   [smg]
   name = MY SMG
   magazine = 45
   price = 500
   ```

   A key you leave out keeps the game's value.
3. **Start the game**: a new mod is On (Options > Mods: **Same files on every PC** online). Start Survival: the shop's SMG sign
   reads MY SMG, 500 points, and its magazine holds 45 rounds. The console / `hotd.log` says
   `weapons.ini: 3 values from ...\mods\weapons\my-guns\weapons\weapons.ini`.
4. **Read `mods.log`**: under `[my-guns]  ON`: `changes:  weapons\weapons.ini`.
5. **Sounds**: save `smg_fire.wav` / `smg_reload.wav` next to `weapons.ini` (the names are `fire_sound` / `reload_sound`
   of the section) to give the weapon your own sounds.

Headless check: `bin\hotd.exe --mod my-guns --survival-test 3 --survival-cycle-weapons --survival-weapons-wave 1 --mute`
ends with a `weapons(shots/reloads/kills)=...` line; changing `[pistol] magazine = 12` moves its numbers
(`pistol=18/2/6` against the game's `pistol=11/2/3`).

## Online

Every PC needs the **same** `weapons.ini` and sounds (the Mods page says "Same files on every PC"): damage and magazine
sizes are game logic.

## Limits

- No new weapon types or new behaviors: the six weapons' keys only.
- The arcade shows no gun in the hand outside VR, so `model` is not drawn on screen.

## Troubleshooting

| `mods.log` says | Meaning |
|---|---|
| `not a file this folder uses` for a `.wav` | The `weapons\` folder uses `weapons.ini` and the `<name>.wav` files named in it. |
| the sound does not play | `fire_sound` / `reload_sound` in the ini and the file name differ; the stand-in plays until the file exists. |
