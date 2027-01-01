# Modding Guide

A mod is a folder you drop into the game's `mods\` folder. You switch mods on and off, set their order and change their
settings in the game (**Options > Mods**, both menu styles). No programming, no rebuild. This guide has **one page for every
kind of mod**: what it changes, how the game uses it, where the files go, a tutorial from zero, the settings, what
`mods.log` says when something is wrong, and what cannot be modded.

Mods change **how the game looks and sounds** (models, textures, sounds, music, HUD, subtitles, languages). They never
change how it plays, with two exceptions that say so: a **weapons** mod and a **custom Survival arena** (every online player
needs the same ones: [online co-op](modding/online.md)). Scores, high scores and the game's own checks are the same with
any mod on or off, and **Mods Off = the original game**, byte for byte.

## Your first mod in five minutes

You need nothing but the game and Notepad. This mod makes the player's bullet row **green**; it holds no pictures at all.

1. Open the game's `mods\` folder (Options > Mods > **Open Mods Folder**, or open `mods\` next to `bin\` in the game folder).
2. Make the folders `mods\hud\my-first-mod\hud\` (the last one is called `hud`).
3. In it make a text file `hud.ini` with these two lines:

   ```
   [s010]
   tint = #6BFF8C
   ```

4. Start the game. A new mod is **On**: Options > Mods lists **my-first-mod** (the folder's name). Start Chapter 1:
   the bullets under your crosshair are green.
5. Something wrong? Options > Mods > **Open Mods Log** shows what the game read from your mod and why anything was
   ignored ([mods.log](modding/mods-log.md)).

Next, give it a name and a description: add a `mod.ini` ([mod.ini reference](modding/mod-ini.md)). To change a picture
instead of a tint, export the originals ([exporting](modding/exporting.md)), edit one and drop it in with the same name
([HUD](modding/hud.md)).

## Every kind of mod

| Kind | What it changes | Page |
|---|---|---|
| Textures | The pictures on the 3D models; recolor rules (blood and more) | [textures](modding/textures.md) |
| Models | Props, world pieces, creatures, people and bosses, per part | [models](modding/models.md) |
| Rigged characters | One skinned mesh for a whole person or zombie, with its own animation clips (Highly Experimental) | [rigged characters](rigged_characters.md) |
| Sounds and voices | Every sound effect and voice line (PC cue numbers, arcade codes) | [sounds](modding/sounds.md) |
| Music and the Jukebox | The CD tracks, the arcade board's songs, the menu music | [music](modding/music.md) |
| Weapons | Survival / Horde guns: stats, price, models, sounds | [weapon-mods](modding/weapon-mods.md) |
| Maps | Custom Survival arenas | [maps](modding/maps.md) |
| Scenes | Scripted cut-scenes (an intro or the menu's background) | [scenes](modding/scenes.md) |
| Characters | Character Creator characters, share codes | [characters](modding/characters.md) |
| HUD | The 2D pieces: frames, bullets, torches, prompts, weapon icons | [hud](modding/hud.md) |
| Crosshairs | Your own sights | [crosshairs](modding/crosshairs.md) |
| Splash screens | The start-up picture | [splash](modding/splash.md) |
| TotD0 back prop | What the players carry in Typing of the Dead 0's cut-scenes | [totd-prop](modding/totd-prop.md) |
| Languages | Translations and fixes (`languages\`, not a mod) | [languages](modding/languages.md) |
| Subtitles | The cut-scene captions: text, timing, size, place | [subtitles](modding/subtitles.md) |
| Fonts | The letters of a language | [fonts](modding/fonts.md) |
| Built-in mods | Ragdoll, Rainbow Blood, Big Head, Hermit Fly Head, HOTD2 Effects, Bodies Stay and their settings | [Ragdoll](modding/ragdoll.md), [Rainbow Blood](modding/rainbow-blood.md), [Big Head](modding/big-head.md), [Hermit Fly Head](modding/hermit-head.md), [HOTD2 Effects](modding/hotd2-effects.md), [Bodies Stay](modding/bodies-stay.md) |
| Mod packs | Many mods as one row, with "choose one" groups | [packs](modding/packs.md) |

And the reference pages every kind uses:

| Page | What it explains |
|---|---|
| [The mods folder](modding/mods-folder.md) | The category folders, file layout, the Mods page, command line |
| [Exporting the originals](modding/exporting.md) | `--export-all` and the smaller exports: the names every mod uses |
| [mod.ini reference](modding/mod-ini.md) | Every key, `[settings]`, `format` versions, depth |
| [mods.log and crash reports](modding/mods-log.md) | How to read the log; which mod crashed |
| [Online, priority and conflicts](modding/online.md) | Who must match online, which mod wins |
| [What cannot be modded](modding/limits.md) | The limits, and total conversions (fork the MIT source) |
| [For developers](modding/developers.md) | How mods work in the code |

## The loop (all kinds)

1. **Export** the original with `hotd --export-all C:\work\export` (from your own game files; the file names it writes are the
   names a mod uses).
2. **Edit** in Blender / Audacity / an image editor / a text editor.
3. **Drop** the file into your mod's folder under the same name: `mods\<category>\<mod>\...`.
4. **Check** in game (a new mod is On; Options > Mods has the order and settings), then read **mods.log**.

Share only what you made. Never share files exported from the game, and never the game's files themselves. To share a
mod, zip its folder (`my-mod\mod.ini`, `my-mod\textures\...`); players unzip it into `mods\<category>\`.

## Where things are

| Place | What |
|---|---|
| `mods\<category>\<mod>\` in the game folder (next to `bin\`) | Your mods (drag and drop) |
| `languages\`, `languages\custom\` | Languages and your fixes (not mods) |
| `data\fonts\` | Fonts for languages |
| the settings folder (`settings\` in the portable package; next to `launcher.ini`) | `mods.log`, `crosshairs\`, `characters\`, `subtitles\` |
