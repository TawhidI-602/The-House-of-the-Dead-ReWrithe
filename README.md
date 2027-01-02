<div align="center">

# The House of the Dead: ReWrithe

**The 1997 arcade game and its 1998 PC version, rewritten in C++ as one modern game.**

[**Download**](https://github.com/TawhidI-602/The-House-of-the-Dead-ReWrithe/releases/latest) ·
[Trailer](https://youtu.be/Fckfi2QLn88) ·
[What's new](CHANGELOG.md) ·
[Install](docs/guide/install.md) ·
[Make a mod](docs/modding.md) ·
[Artwork](artwork/README.md) ·
[Report a bug](https://github.com/TawhidI-602/The-House-of-the-Dead-ReWrithe/issues)

[![Watch the v1.5.0 trailer](docs/images/hero.jpg)](https://youtu.be/Fckfi2QLn88)

</div>

ReWrithe runs on its own: no emulator. It plays the whole arcade game with the arcade's models or the PC's, at any
resolution and frame rate, alone or with friends online, with a mouse, a controller, a light gun or a VR headset.

> **You bring your own game.** No ROMs or game files come with ReWrithe. You need your own
> arcade ROM set and your own 1998 PC game. This is a free fan project, not affiliated with or endorsed by SEGA.

## New in v1.5.0

| ![Four agents from HOTD2 in the Chapter 1 opening](docs/images/hotd2-addon.jpg) | ![Character Creator](docs/images/creator.jpg) |
|---|---|
| **HOTD2 Add-on.** Own The House of the Dead 2? Give the setup your own arcade dump and HOTD2's characters, zombies, bosses, voices, music, HUD and items come to HOTD1. Every part has its own switch. | **Character Creator.** Build a character from the game's bodies, heads and outfits, play as them in the game and its cut-scenes, and share them with a code. *(Experimental)* |
| ![Character Select with The Magician](docs/images/creatures.jpg) | ![The seven cut creatures](docs/images/cut-creatures.jpg) |
| **Play as the creatures.** Every HOTD1 creature is playable: the zombies, The Magician and even the little ones. | **The cut creatures fight at last.** Syndy, Debu, Disiprin, Neozom, Baba, MrG and Lubin, left unused in the arcade's data, now come for you in Survival and Horde. |
| ![Survival in Chapter 2's dining hall](docs/images/survival.jpg) | ![Horde](docs/images/horde.jpg) |
| **Survival** has a new arena, Chapter 2's dining hall, plus Special Rounds and high scores for each arena. *(Experimental)* | **Horde.** The whole story with far more zombies, now with faster reloads and a picture of your weapon. *(Experimental)* |
| ![The Typing of the Dead 0](docs/images/typing.jpg) | ![A typewriter on G's back](docs/images/typewriter.jpg) |
| **The Typing of the Dead 0.** Type the words to kill them, now with your choice of word size and speed. *(Experimental)* | **Typewriters in its cut-scenes.** Model: ["Low Poly Typewriter"](https://opengameart.org/content/low-poly-typewriter) by **Jerd** (CC0), adapted for ReWrithe. |

Also new: Custom Soundtracks (pick a song for the menu, each chapter, the bosses and the credits, or drop in your own), a
Prototype Add-on, a new Mods page with drag and drop, RS3 Reaper light gun support, arcade music at the real cabinet's speed, faster loading and a smoother menu. The full list is in the
[changelog](CHANGELOG.md) and the [release notes](docs/release/notes_v1.5.0.md).

## Get started

1. **Download** the file for your system from the [latest release](https://github.com/TawhidI-602/The-House-of-the-Dead-ReWrithe/releases/latest) and unzip it.
2. **Start the setup**: `HOTDReWritheSetup.bat` on Windows, `hotd-setup.sh` on Linux and Steam Deck.
3. **Drop in your files**: the arcade ROMs and the PC game, as a zip, a folder or a CD image. Each one is checked at once, and
   the setup says what is wrong if a file does not fit.
4. Press **Install**, then **Play**.

| You need | |
|---|---|
| **Arcade ROMs** | MAME's `hotd` set, **Revision A** only |
| **1998 PC game** | The US or European release works best |
| **Windows** | Windows 10 or 11, 64-bit, 4 GB RAM, graphics with OpenGL 3.3 or DirectX 10.1 (integrated graphics are fine) |
| **Linux, Steam Deck** | 64-bit, glibc 2.31 or newer, OpenGL 3.3 |
| **macOS** | macOS 11 or newer, Apple silicon or Intel |
| **HOTD2 Add-on** *(optional)* | MAME's `hotd2` set (USA). The game then uses up to about 2 GB of memory |

ReWrithe is not code-signed, so Windows may warn you the first time: click **More info**, then **Run anyway**.
Step by step for every system, and help when something goes wrong: [Install, update and fix problems](docs/guide/install.md).

## What you can play

- **Arcade**: Chapters 1 to 4 with every route and ending. The game logic matches the arcade frame by frame in replays of the
  whole game.
- **PC Mode** and **Boss Mode**: the 1998 PC version's own characters, rules and boss clock.
- **Co-op**: 2 players on one PC, up to 4 *(experimental)*, with computer teammates if you like. **Online co-op** for up to
  four PCs with a short join code, no server and no account.
- **Survival**, **Horde** and **The Typing of the Dead 0** *(all experimental)*: endless rounds in an arena, the whole game with
  far more zombies, and the whole game played by typing.
- **Extras**: a Gallery of every model, a cut-scene viewer, a Jukebox, Photo Mode, Sonic Mode and the PC version's secret codes.

## Make it yours

- **Look**: arcade or PC models, or a mix. Widescreen, a CRT filter, crosshairs, blood colors, two menu styles.
- **Sound**: arcade or PC, chosen separately for music and effects.
- **Controls**: mouse, keyboard, PlayStation, Xbox and Switch controllers with gyro aiming, light guns (Sinden, Gun4IR,
  AimTrak, RS3 Reaper), Wii Remotes, and VR headsets *(experimental)*.
- **Languages**: 33. Most are machine translations, so corrections from native speakers are very welcome.
- **Steam library and desktop**: covers, backgrounds, logos and wallpapers in [artwork](artwork/README.md).
- **Mods**: textures, models, characters, sounds, music, weapons, HUDs and arenas, with a [guide](docs/modding.md) for each.

## Guides

| Playing | Going deeper |
|---|---|
| [Install, update and fix problems](docs/guide/install.md) | [How the game works](docs/overview.md) |
| [Menus, screens and picture options](docs/guide/menus.md) | [Modding guide](docs/modding.md) |
| [Mouse, keyboard, controllers and light guns](docs/guide/controllers.md) | [Translate ReWrithe](docs/translating.md) |
| [Modes](docs/guide/modes.md) | [Building from source](docs/guide/building.md) |
| [Online co-op](docs/guide/online.md) ([step by step](docs/online_howto.md)) | [How the rewrite is checked](docs/proof.md) |
| [VR](docs/guide/vr.md) | [Performance](docs/performance.md) |
| [Languages, subtitles and the Spanish dub](docs/guide/languages.md) | [All changes since the first release](CHANGELOG.md) |

## Good to know

- **Experimental** means it plays, but has rough edges: Survival, Horde, The Typing of the Dead 0, the Character Creator, 3 and 4
  players and VR.
- The **Android** version has not run on a real phone yet, and the standalone **Quest** version is still very buggy. For VR, use a
  headset connected to a PC.
- **Linux** and **macOS** versions are built and tested automatically, not by a person.
- Online, every player needs the same version of ReWrithe and the same game files.
- Found a bug? Open an [issue](https://github.com/TawhidI-602/The-House-of-the-Dead-ReWrithe/issues) with `settings\hotd.log` and
  a short note of what you did. Never attach game files.

> **Health warning:** the game has flashing lights (gunfire, hit flashes). A few people may have seizures from flashing
> lights. Stop playing if you feel unwell. **For adults:** horror violence and blood.
>
> **AI disclaimer:** ReWrithe was made with AI assistance: AI tools helped reverse engineer the original game and combine its
> code to bring the arcade and PC versions together. No generative AI has been or ever will be used to create artistic assets.
> Everything you see and hear comes from the original games or from human-made work. Any new model, texture or sound effect will
> always be made by humans.

## Thank you

- **[HOTD2RE](https://github.com/GitFist/hotd2-re)** by GitFist and **[Typing of the Dead EX](https://github.com/Tenome/Typing-of-the-Dead-EX)**
  by Tenome. Their notes on the HOTD2 file formats showed me where to look and sped up the work on the HOTD2 Add-on a lot.
- **vdlex0** and **mindcycle11** (RS3 Reaper light gun), **zedhqx4** (Wii Remotes), **PhobosAnomaly666** (French),
  **3lc3z4r** (the Spanish PC version), **RUNESA** (the secret codes).
- **Jerd** for the typewriter in The Typing of the Dead 0: ["Low Poly Typewriter"](https://opengameart.org/content/low-poly-typewriter)
  on OpenGameArt (CC0).
- **Xelu** and **[Kenney](https://kenney.nl)** for the button icons (CC0).
- The **MAME** team and everyone who tested, reported bugs and sent ideas.

Everyone and everything else: [credits](docs/release/CREDITS.txt) and [notices](NOTICE.md).

## Legal

The House of the Dead is a trademark and copyright of SEGA. ReWrithe is reverse-engineered from the original games for
preservation and interoperability. No ROM, executable or extracted game file is part of this repository or its downloads;
everything of the game is read from your own files when you play. ReWrithe's own code is under the [MIT license](LICENSE).
