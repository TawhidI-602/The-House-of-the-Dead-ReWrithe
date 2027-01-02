# The House of the Dead: ReWrithe v1.5.0

The biggest update so far, and most likely the last big one. Thank you for playing, testing and reporting. Fixes may still come, and the source stays open for anyone who wants to build on it.

You need your own arcade ROMs (MAME's `hotd`, Revision A) and your own 1998 PC game. **No game data is included in any download.** Coming from v1.4.1? The game offers the update itself and keeps your settings and game files.

## New

- **HOTD2 Add-on.** Own The House of the Dead 2? Give the setup your own arcade dump (Options > System > Repair / Change Files > HOTD2 Add-on) and it brings HOTD2's characters, zombies, bosses, civilians, voices, music, HUD, gun, blood, items and car to HOTD1. Every part has its own switch and an example picture. HOTD2's PC version is optional and adds the HOTD1 recap scene. Please don't share what is built from your copy.
- **Prototype Add-on.** The same idea for the 1997 arcade prototype: its logo, chapter cards, Continue and Game Over screens and more.
- **Character Creator** (Extras, Experimental). Build a character from the game's bodies, heads and outfits, with your colors, size and hurt sound. Play as them, see them in the cut-scenes, share them with a code.
- **Play as the creatures.** The zombies, The Magician and every other HOTD1 creature. Online, everyone sees them.
- **The cut creatures fight at last.** Syndy, Debu, Disiprin, Neozom, Baba, MrG and Lubin, in Survival and Horde. Arcade and PC Mode stay as the originals have them.
- **Survival** (Experimental). A new Chapter 2 arena, Special Rounds with a free Max Ammo at the end, and high scores for each arena (#95).
- **Custom Soundtracks.** Pick a song for the menu, each chapter, the bosses and the credits, or drop your own .mp3, .ogg or .wav into the Custom Soundtracks folder.
- **Arcade or PC sound**, chosen separately for music and effects (#50, #93).
- **The Typing of the Dead 0** (Experimental). Word Size, Word Speed (#128), a Word Randomizer, spaces typed for you, and typewriters in the cut-scenes.
- **Mods by drag and drop**, a new Mods page, and a [guide](https://github.com/TawhidI-602/The-House-of-the-Dead-ReWrithe/blob/main/docs/modding.md) for every kind: textures, models, characters, HUDs, sounds, music, weapons and arenas.
- **RS3 Reaper light gun** (Windows, #115): recoil, slide lock, ammo lights and rumble. By vdlex0; thanks to mindcycle11.
- **Shot Damage** (#65), **Blink Smoothing**, **Start Straight Into Arcade** (#114), a **Freeze Key** (#112), and **HOTD2 Effects**, where bodies sink into a pool of blood.
- **Android version** (Experimental): not tested on a real phone yet.

## Better

- The arcade music plays at the speed of the real cabinet (#26). It was up to 3.5 % fast.
- Chapters load faster and the main menu is smoother, most of all the first time you start the game.
- All settings pages are redone: a list on the left, the details on the right.
- PC models with PC Renderer: Direct3D look closer to the 1998 PC game (#103).
- "16:9" stays 16:9 on ultrawide screens; "Fill" is the old behavior (#122).
- Horde and Survival: faster reloads that differ by weapon, and a picture of your weapon.
- French improved by a native speaker, PhobosAnomaly666 (#130).

## Fixed

- Flickering windows, walls and decals, mostly on AMD graphics cards (#66, #129).
- Four-player online games started from the menu (#117).
- Long Survival games crashing around round 26, and the pause in Chapter 4's arena.
- Horde: creatures that turned away and stood still (#127), and the freeze after Chapter 4's second boss (#101).
- Chapter 1's canal water turning into long streaks (#59); black kitchen walls in Chapter 2 with PC models (#103).
- Music that kept playing with Music Off or at 0 % (#120), and the arcade's menu song (#105).
- Pause: with the mouse resting on Exit, choosing Continue with the keys no longer ends the game.
- Light guns: F9 needs Shift while you play (#104). VR: holding the trigger skips cut-scenes wherever you point (#116). Solo Player Seat: no desktop cursor over the game (#88).
- Linux, Steam Deck and macOS: mods made on Windows load.
- Menus in Russian, Japanese, Chinese, Arabic and other languages: full size, right colors, nothing cut off.

Everything else is in the [changelog](https://github.com/TawhidI-602/The-House-of-the-Dead-ReWrithe/blob/main/CHANGELOG.md), and every detail for modders is in [docs/changelog/1.5.0.md](https://github.com/TawhidI-602/The-House-of-the-Dead-ReWrithe/blob/main/docs/changelog/1.5.0.md).

## Good to know

- Online, every player needs v1.5.0.
- Survival, Horde, The Typing of the Dead 0, the Character Creator, 3 and 4 players and VR are experimental. The Quest version is still very buggy; a headset connected to a PC works better.
- With the HOTD2 Add-on, chapters take longer to load and the game uses up to about 2 GB of memory.
- The Linux and macOS versions are built and tested automatically, not by a person.
- Most of the 32 translations are made by machine. Corrections from native speakers are welcome.
- With PC models, the Chapter 1 slugs vanish while they spit, as in the 1998 PC game. Models: Mixed shows them.
- The program is not signed, so Windows may warn you: **More info**, then **Run anyway**. Defender may flag `hotd.exe` by mistake; the checksums are in SHA256SUMS.txt.

## Downloads

| File | For |
|---|---|
| hotd-rewrithe-v1.5.0-win64.zip | Windows 10 / 11 (64-bit) |
| hotd-rewrithe-v1.5.0-linux-x86_64.tar.gz | Linux, Steam Deck |
| hotd-rewrithe-v1.5.0-macos-universal.zip | macOS 11 or newer (Apple silicon and Intel) |
| hotd-rewrithe-v1.5.0-quest3-experimental.apk | Meta Quest 3 without a PC (**very buggy**) |
| hotd-rewrithe-v1.5.0-android-experimental.apk | Android 9 or newer (**untested on a device**) |
| SHA256SUMS.txt | The checksum of each file |

Found a bug? Open an [issue](https://github.com/TawhidI-602/The-House-of-the-Dead-ReWrithe/issues) with `settings\hotd.log`. Never attach game files.

## Thank you

Special thanks to [HOTD2RE](https://github.com/GitFist/hotd2-re) by GitFist and [Typing of the Dead EX](https://github.com/Tenome/Typing-of-the-Dead-EX) by Tenome. Their notes on the HOTD2 file formats showed me where to look and sped up the work on the HOTD2 Add-on a lot. Thanks also to Jerd for the typewriter model (["Low Poly Typewriter"](https://opengameart.org/content/low-poly-typewriter), CC0), vdlex0, mindcycle11, PhobosAnomaly666, and everyone who reported a bug or sent an idea.

A free fan project, not affiliated with or endorsed by SEGA. **AI disclaimer:** ReWrithe was made with AI assistance: AI tools helped reverse engineer the original game and combine its code to bring the arcade and PC versions together. No generative AI has been or ever will be used to create artistic assets. Everything you see and hear comes from the original games or from human-made work. Any new model, texture or sound effect will always be made by humans.
