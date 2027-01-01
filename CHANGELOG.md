# Changelog

All notable changes for players. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/); versions
follow [Semantic Versioning](https://semver.org/). The game shows this version's section once after an update and in
Options > System > What's New.
## [1.5.0] - 2027-01-01

**The HOTD2 Add-on.** If you own The House of the Dead 2, drop your own arcade dump into the setup and ReWrithe builds the
add-on from it on your PC: HOTD2's look and sound in HOTD1. No game data comes with ReWrithe. The full list of changes, with
the details for modders, is in docs/changelog/1.5.0.md.

### Added
- **HOTD2 Add-on** (Options > System > Repair / Change Files > HOTD2 Add-on): HOTD2's characters, zombies, slugs, frogs, bats, worms,
  bosses, civilians and their voices, HUD, chapter cards, crosshairs, gun, shot hits, blood, items, music and car, each with
  its own switch and an example picture. The PC version of HOTD2 is optional and adds the HOTD1 recap scene, its bodies and
  three more crosshairs. The file formats are known thanks to HOTD2RE by GitFist and Typing of the Dead EX by Tenome.
- **Prototype Add-on** (Options > System > Repair / Change Files > Prototype Add-on): if you own a dump of the 1997 arcade
  prototype, its title logo (also with a second "The", which the prototype does not have), first two chapter cards, Continue and Game Over screens, two boss pictures, Cyril's axe and
  Kenfis (a dog without wings) in the normal game, each with its own switch. No game data comes with ReWrithe.
- **Character Creator** (Extras, Experimental): make your own character from the game's bodies, heads, tops and bottoms, with
  your colors, size, hurt sound and blood, and share it as a code. Colored hair and beards keep their strands.
- **More characters**: play as the zombies, The Magician or Syndy (Character Select and PC Mode). Character Select also comes
  before Survival, Boss Mode and The Typing of the Dead 0.
- **Every HOTD1 creature is playable**: the little ones and all the others, the cut ones too. Online, everyone sees them; a HOTD2 character is seen as itself by players who have the pack too.
- **The cut creatures fight** (Survival and Horde only): Syndy, Debu, Disiprin, Neozom, Baba, MrG and Lubin, with their own cries,
  wounds, torn-off parts and hit reactions. Arcade and PC Mode stay as the original has them.
  Syndy keeps her own walk and pose from the game's files and swings her mallet in both hands.
- **Custom Soundtracks** (Options > Audio): your own song, or any of the games', for the menu, each chapter, the bosses, the
  Magician and the ending credits.
  Drop .mp3 / .ogg / .wav files into the Custom Soundtracks folder.
- **Music and sound effects apart** (Options > Audio): pick the arcade or the PC sound for each.
- **Survival** (Experimental): a new arena, Chapter 2's dining hall, and **Special Rounds**: the dogs, the slugs, the little creatures,
  the bats, the axe throwers, Harris or the falling Ebitans, with a free Max Ammo at the end.
- **Survival high scores for each arena** (#95): the ten best of each, and an All Arenas table.
- **Shot Damage** (Options > Gameplay, #65): 25-400 % in Story and Horde. Anything but 100 % enters no high score table.
- **The Typing of the Dead 0** (Experimental): Word Size and Word Speed (#128), Word Randomizer, spaces typed for you, and the
  players carry a typewriter in the cut-scenes.
- **Modding**: a guide for every kind of mod (docs/modding.md), mods and languages by drag and drop, mod packs, rigged
  characters, playable characters, custom HUDs, crosshairs, chapter cards, sounds, music and Survival arenas.
- **HOTD2 Effects** (Options > Mods, Experimental): dead creatures sink into a pool of blood, as in HOTD2.
- **RS3 Reaper light gun** (Options > Controls > Light Gun Feedback, Windows, #115): recoil on every shot, the slide locks when empty,
  the ammo lights, and a rumble when you are hit. One or two guns, found by themselves. By vdlex0; thanks to mindcycle11.
- French improved by a native speaker, PhobosAnomaly666 (#130).
- Blink Smoothing (Options > Video): things that blink out every second frame are drawn see-through instead.
- Start Straight Into Arcade boots like a cabinet and returns to the attract (#114). A Freeze Key (Pause / Break) holds the
  game with no menu (#112).
- Android phone / tablet build (Experimental, not tested on a device).

### Changed
- The Mods page and all settings pages are redone: a list on the left, the details on the right.
- Video > Aspect: "16:9" keeps a real 16:9 picture on an ultrawide screen; "Fill" is the old behavior (#122).
- The attract's "1998, 12, 18" card fills a widescreen picture.
- Horde: every section mixes its creatures, all seven cut ones among them, instead of sending the same one again and again.
- Horde and Survival: faster reloads that differ by weapon, a picture of your weapon, and slower runners.
- Character Select with 3-4 players: everyone picks with their own controller, all over the page, and player 1's controller
  starts the game.
- The Typing of the Dead 0: creatures attack only when their word's time is up, and hidden creatures have no word.
- The Typing of the Dead 0: a phrase typed on a boss fires one shot at its weak spot, no longer a burst.
- PC models with PC Renderer: Direct3D look like the 1998 Direct3D game: colors, fades, see-through polygons, the grey scenes
  (#103).
- Faster: Chapter 1 takes about 40 % less time a frame than in 1.4.1. Survival no longer stutters in the middle of the
  first round.
- The arcade music plays at the real cabinet's speed (#26): each song's loop is within about 0.2 % of recordings of the
  real board (it was up to 3.5 % fast). For Sound Chip: Accurate.
- Chapters load faster, and the HOTD2 Add-on needs about a third less memory. The menu no longer stops for a second after it
  opens, and the very first start prepares the graphics in the background (it stopped the menu for up to 11 seconds).

### Fixed
- 2-4 players out of lives at once: every CONTINUE? stands next to its own number, and none (nor GAME OVER) loses its first
  letter. Lives above 5 look the same for all four players.
- HOTD2 Add-on, 3-4 players: hurt marks in each player's color: red, blue, green, yellow. CONTINUE? no longer runs off the screen.
- 3-4 players: a HOTD2 or custom character picked for player 3 or 4 is now in the cut-scenes too, and keeps green or yellow (lamps,
  label, gun flash, crosshair, hurt marks). Rogan as player 3 or 4 wears his coat in every cut-scene.
- Starting a chapter or a boss with fewer lives than Max Lives no longer shows extra lamps for a moment (with the HOTD2 Add-on
  also during a boss's intro).
- Pause: with the mouse resting on Exit, choosing Continue with the arrow keys and Enter no longer ends the game.
- Survival, Chapter 4's roof: no more freeze of almost a second in the first round. With the HOTD2 Add-on, no hitch at the
  first subtitle.
- Linux, Steam Deck and macOS: mods written on Windows (a model named as models\q.obj in mod.ini) load too.
- Menu: on a slow PC the main menu no longer fades away while it loads and swallows the first key.
- Quitting after a visit to the Jukebox no longer leaves four hidden copies of the game measuring songs in the background.
- Classic menus in Russian, Japanese, Chinese, Arabic and the other languages with their own letters: rows at full size and in
  their colors (they were small and gray).
- Long or translated menu texts no longer overlap or get cut off (setting names and values, PC Mode's character select, the Mods, Cut-scenes and Gallery pages).
- The setup's explanations of a wrong or damaged file are in all 33 languages (they were English).
- Settings, scores, unlocks and characters that cannot be written (read-only folder, full disk) now show one notice; a full disk no longer empties a score table.
- A half-downloaded .zip, a folder that cannot be written (read-only, disk full, path too long) and a damaged mod song now say what is wrong; a zip of another game is no longer called a disc image.
- Languages: the Remake settings pages were English in every language; Japanese, Chinese and Thai descriptions were cut off; Open Mods Log was not translated.
- Arcade models: flickering windows, decals and other overlapping surfaces, mostly on AMD cards (#66, #129).
- Arcade models: the canal water in Chapter 1 no longer turns into long streaks (#59).
- PC models: black kitchen walls in Chapter 2, see-through barrels and dying creatures (#103); the film scratches on the chapter
  cards cover the whole screen again (#102).
- Music Off and Music Volume 0 % also silence the arcade's songs (#120). Sound: Arcade also plays the arcade's menu song (#105).
- Online with four players from the menu: "Player 2's game is different at the start" (#117).
- Horde: creatures that turned away and stood still for good (#127); the freeze after killing Chapter 4's second boss with a very
  strong shot (#101); creatures no longer appear beside the camera.
- Survival and Horde: Syndy's boots no longer sink into the ground.
- Survival: long games no longer crash around round 26.
- Solo Player Seat: Player 2 no longer shows the desktop's cursor over the game (#88).
- Light guns: F9 (calibration) needs Shift while you play, so a border button no longer starts it (#104).
- VR: holding the trigger skips cut-scenes wherever you point (#116).
- Korean: the name of Horde (#108).
- Prototype Add-on: Kenfis as a choice (Automatic, Version 1-3, Off); build the add-on again to get it.
- HOTD2: Franklin's see-through plates show what is inside; mouths and eyes no longer take the blood color in the Character Creator.
- Mod pack pages: All On / All Off; the preview picture is the picked row's, also for the Title Logo.
- Character Creator and Gallery: characters start paused (Play button), HOTD2 creatures stand instead of walking, the Burner's feet face forward, zombie portraits fit, and playable creatures no longer show a human hand in cut-scenes.

### Known issues
- Survival, Horde, The Typing of the Dead 0, the Character Creator and VR are experimental.
- With the HOTD2 Add-on a chapter takes longer to load.

## [1.4.1] - 2026-11-13

**About the sound:** it is still not "accurate" everywhere. Tell me which track or sound effect sounds off, and where
(#26).

### Added
- **Wii Remote support** (Experimental; Windows, Linux, macOS): use a Wii Remote as a pointer gun, off until you enable
  it (Options > Controls > Wii Remotes). Added by **zedhqx4** (GitHub PR #85); the protocol and calibration notes come
  from **GitFist**'s hotd2-re.
- **Mixed Models** (Options > Video > Models: Arcade / PC / Mixed): pick the models per group on the Mixed Models page:
  Players and humans, Creatures, Bosses, World, Effects, HUD and Arcade Extras. Where the PC files lack a model (the cut
  creatures too), the arcade model fills in. Not on the Quest (#49).
- **PC Renderer** (Options > Video): Software or Direct3D (#79).
- **A new main menu**: Story Mode, More Modes, Extras, Options and Quit, with Survival and Horde sub-menus (#89).
- **Custom splash screens**: mods of the type `splash` (PNG / JPG) (#83).
- **VR**: **Gun Hand (VR)** Right / Left (#86); creatures that appear outside the flat view fade in, and the scenery at
  the sides shows (#78); **Cut-scene Crosshairs** Hide / Subtle / Show (default Hide; flat game and VR, #80). 

### Changed
- **Sound (Accurate)**: the lead melody of the boss, Chapter 2, Chapter 3, chapter clear and Magician songs now matches
  the arcade sound, checked against a recording of an arcade board (#87).
- Remake menu: with the keyboard or a pad, a page opens on its first row, and Back returns to the group's item.

### Fixed
- G's voice as Player 1 and the Solo Player Seat crosshair (#88).
- The attract's third demo (#84).
- Sophie's body with PC models (#81).
- Survival, Chapter 4's roof: the glitched creature textures.
- PC Mode: the Researcher holds her gun in the cut-scenes, as on the 1998 PC (#90).
- PC Mode with the arcade models: the worms' shadows on Chapter 1's bridge sit under them (#91).
- The good ending: Sophie's "Thank you" plays again (#92).
- Steam Deck / Linux: the main-menu music falls back to the arcade's song when the PC files give none, and CD images' files are found whatever their case; hotd.log says why (#94).
- PC Mode: no Character Select after PC Mode's own character screen.
- Mixed Models: the players in the opening car follow Players and humans.
- Linux and macOS: build fixes.

### Known issues
- VR is experimental; the Quest build is extremely buggy (PC VR is recommended).
- The tempo of the arcade music is about 4 % fast compared with a board recording (#26).

## [1.4.0] - 2026-11-10

**About the sound:** it is not "accurate" yet. I tried to make improvements to the arcade sound chip
(Options > Audio > Sound Chip), but it needs feedback from true fans: tell me which track or sound effect sounds
off, and where.

### Added
- **Online without port forwarding**: send your Join Code as always; the game now punches through most home routers by
  itself. With strict routers your friend gets a Reply Code to send back, and the host pastes the whole chat once for
  the squad. No servers, no accounts (Online Co-op > Address Lookup; Off = as before). Very strict networks (some mobile
  / carrier-grade NAT) may still need UPnP or port forwarding.
- **Survival**: online co-op for up to four PCs; two new arenas (Chapter 3's platform, Chapter 4's roof facing the
  Magician's doorway); **dog rounds** every 7th or 8th round, and clearing one gives **MAX AMMO** to every player.
- **Character Select** (Options > Gameplay, On): pick your character before Arcade / Chapter Select, 1-4 players. Rogan
  and G keep their own color and gunshot in any seat.
- **Photo Mode** (F8, or the pause menu; offline only): a frozen game, a free camera, FOV, HUD hide, full-size F12 shots.
- **Model packs** for mods (OBJ / glTF / GLB, or other game models; docs/modding.md) and the **Hermit Fly Head Mod**
  (the Hermit wears the game's own unused fly head, arcade models).
- **Editable subtitles** (Options > Gameplay > Subtitles: Off / Original / Custom, and Subtitle Size): change a line's
  text, timing, size or position in `subtitles\en.txt`.
- **The Typing of the Dead 0** (Experimental): SEGA's rules, your own word packs, Practice drills, Mutators, Speak the
  Words, a live WPM line and a Statistics page.
- **Sound Chip** (Options > Audio): Accurate (five fixes over MAME's chip emulation) or MAME.
- **17 more languages** (machine translated, 33 in all).
- **Cheats** (main menu only, offline only, never saved).
- **VR (Experimental, still buggy; PC VR recommended)**, single player only (no Online Co-op, no 2 / 4 players): the "... VR" exe starts in VR (SteamVR, Quest Link); Dual Pistols (VR), Laser (VR) and
  Crosshair (VR) in Options > Gameplay; shake or flick the gun to reload; the world all around you; cut-scenes around
  you or on a cinema screen; chapter cards, credits and the title on a big screen in the dark; hands only while you
  play; the desktop window as one eye, both eyes or the flat game (vr.ini `desktop_view`); the main menu first, on a
  big screen in the headset (the right controller points); pause with Y or the left menu button (an on-screen hint).
  Comfort options in Options > Gameplay: View (VR) Immersive / Screen (the whole game, play too, on a big screen at a
  distance, aimed through it: against motion sickness), Screen Distance (VR) and Screen Size (VR), Cut-scenes (VR)
  World / Screen and Comfort Vignette (VR); not set, vr.ini decides (nothing changes until you pick one).
  Hands in Menus (VR) (on by default): your hands and gun in front of the menus' big screen. Survival / Horde: flick
  the right thumbstick left / right to switch weapons. Shaking or flicking to reload never skips a cut-scene.
- **Meta Quest 3 standalone (EXTREMELY BUGGY, EXPERIMENTAL)**: a separate APK that runs on the headset itself. A first
  test build with bugs: for now, playing on your PC with the headset (Quest Link / Air Link / SteamVR) is the
  recommended way to play in VR. It lowers its resolution only when the headset's GPU falls behind (never below 80 %),
  and plays its sound through OpenSL ES (no more crackling).
- **Horde Mode** (More Modes > Horde), **Experimental / Proof of Concept**: the arcade game from Chapter 1 with many
  more zombies at once, after HOTD1 Remake's Horde mode, with Survival's weapons as pickups. Horde Size: Low / Normal /
  High; its own top 10. Local games only.
  - Weapons and ammo also come from crates and breakable props (one in 3), from each researcher you save, and float in
    Chapter 4's bonus room; your weapons stay with you after a continue; picking up ammo for a gun you already have no
    longer switches to it.
  - Upgrades (Quick Reload, Big Mag, then Max Ammo): from some crates, for saving every researcher of a chapter, and for
    finishing a chapter without losing a life (announced on screen).
  - Some creatures are already standing at a stop when you arrive (only where the arcade's own creatures walk), and the
    cut creatures Syndy, Baba, Neozom, Disiprin and Debu show up among the extra creatures (arcade models).

### Changed
- **The Magician's Hand** (Survival / Horde): 36 shots instead of 12, a faster reload, more damage and a bigger blast;
  kept when empty (Ammo / Max Ammo refill it). Light guns pick it first.
- PC models keep the PC game's storm sky after the Magician, as THOTD.EXE does.
- VR: shots beside or behind the screen no longer fire or reload (aim below the screen to reload); the HUD comes in
  front of close creatures; the comfort vignette is off by default.
- US spelling ("color") in all player-facing text.

### Fixed
- Steam Deck fullscreen (#74); Linux: the Light Guns page crash and per-device mice / light guns (#67).
- The Magician's waist now flashes white when hit (#73); PC models: the sky after the Magician (#55), the staff roll
  (#53), the bonus room (#51).
- Widescreen side strips no longer show the next area through openings at the 4:3 edge.
- Online: the Magician's Hand no longer desyncs; up to 8 Hand explosions at once; with 3-4 PCs a player is no longer
  dropped at the very end of a game.
- Spanish: HOLD YOUR FIRE boxes, the attract's reload board, accented end-screen text, the end screen's chapter number.
- Korean: Curien's name (#77).
- The Typing of the Dead 0: creatures whose word is off screen no longer attack; a clearer miss sound.
- VR: the opening's zombie and researcher no longer sink into the pavement, standing or lying (on the Quest too); the Hangedman fight no longer reloads every
  shot; full-screen fades cover the whole view; the picture upright on SteamVR's virtual headset; closing SteamVR
  mid-game drops back to the flat game.
- The Magician's Hand now damages the bosses that have their own hit rules: the Magician and the Chariot (in Horde the
  Chapter 4 Chariot could not be beaten with the Hand).
- Syndy (Survival, Horde) carries and swings her mallet as a weapon when she walks up to you (her walk swung it about at
  her hip).

## [1.3.1] - 2026-11-07

### Added
- **The Spanish PC version's Castilian Spanish dub** (Spain, "doblaje en castellano"), from your own copy of the 2003 Spanish PC CD (no Spanish file
  is included). Thanks to **3lc3z4r** (YouTube: Cez4rPlay) for the copy, its list of differences and the reference
  playthrough "The House Of The Dead (PC) - Doblaje español ORIGINAL" (https://youtu.be/OVnjusRO1wk). Details in
  `docs/spanish.md`.
  - Setup > **Extras** (also Options > System > Repair / Change Files): an optional box for the Spanish PC copy next to
    your US / EU copy: an installed Spanish copy or the Spanish CD itself (its image, also in a .rar / .7z / .zip:
    the game is unpacked from the CD's cabinet files); the Spanish copy also works as the PC game itself. A copy that
    cannot be used is simply left out (the setup goes on).
  - Options > Audio > **Voice**: Auto / Spanish (Spain) / English, in every mode and with both model sets and both sound
    sources; Options > Audio > **Reload Voice**: On / Off.
  - With the language Español: the Spanish CD's translated pictures (chapter cards, boss cards, RELOAD -> CARGA,
    CONTINUE, the signs, the credits, the map) with the PC models, and most of them with the arcade models too; the
    menu notes say what stays in English.
  - `es.txt` uses the Spanish CD's own terms (Guerrero, Gárgola, Científica, Ajustes ...).
- Options > Gameplay > **Boss Names**: Full / Codenames Only (only "TYPE 27" ... on the boss cards).
- **Rainbow Blood** colours the Magician's afterimages too: each its own colour, as the creatures (both model sets), or
  any colour per phase, or as the game (#54).
- Rainbow Blood's HUD option: only 1P and the torches, in the rainbow's shades as players 3 / 4's colors (not the
  bullets, PRESS START or a subtitle's first letter); the main menu's blood in the rainbow too (Menu Blood, Off by default).

### Fixed
- Every character uses only its own head and body parts in the cut-scenes and endings (another character's head on a
  researcher's body, Curien in the solo ending).
- With PC models in Arcade Mode, Chapter 1's floating skull and plates (a table the PC version doesn't have) are gone,
  as in PC Mode (#52).
- Every hit mark, the slashes and scratches too, follows Options > Hit Marks (#56).
- The attract's white cuts keep black side bars in 4:3 (#57).
- The cut-scene bars slide in smoothly instead of in steps (#58).
- With PC models, the white fade after the Magician's defeat is drawn (#55, in part).
- The Magician's afterimages turn red for his swoops and lunges, as in the arcade (they stayed blue) (#54; arcade
  models).
- PC Mode: a character with more hit points than Max Lives keeps them (#62, in part).
- Chapter Retry keeps the count of rescued researchers that the last chapter's bonus room checks (#47).
- The Spanish 1998 PC release is recognised and named by the files check.
- Online: a joiner playing a character 7-19 is no longer refused as a wrong password.
- Linux / macOS packages: TotD 0's ding sound no longer stops the build's check.

## [1.3.0] - 2026-11-06

### Added
- **The Typing of the Dead 0** (More Modes), **Experimental / Proof of Concept**: The House of the Dead played by
  typing, after SEGA's The Typing of the Dead (2000). Type the word over a creature to shoot it (the first letter locks
  on, each letter is a shot); bats and thrown axes / knives get a letter or two that break into your word; bosses take
  sentences on their weak points between their attacks; quick keys for items, crates and rescues; a grade per kill and
  results per chapter; its own top 10s (one per Sonic Mode preset). Keyboard only, offline only, a placeholder look.
  Tuning in `data\typing\typing.ini` (README). Expect rough edges.
- Survival Mode weapons: the rifle, double pistols, the shotgun and the Magician's Hand (a fireball that explodes at the
  first creature, item, wall or ground on its aim and damages everything around it) next to the SMG, bought in the shop
  between rounds; the shop's items float over their signs as the game's own models.
- Options > Video > VRR (G-Sync / FreeSync), variable refresh rate, default Off (#20): each game frame shown once at the
  game's own rate, Vsync and Smooth Motion off, Borderless exactly the display's size (window capture in screen
  recorders may then show nothing: capture the display).
- Options > Video > Black Level (#23): the arcade picture's black point (64, MAME's, the default; down to 0) brings the
  detail in dark areas back instead of greying it.
- Options > Video > Widen 2D Screens: the title, the chapter cards and the other full-screen pictures stretched up to
  16:9 or kept at the original 4:3.
- VR: Dual Pistols, a gun in each hand with its own aim, laser, trigger and rumble.

### Changed
- Controllers (#36): every pad input has its own whole sensitivity (stick, gyro, touchpad, mouse; no shared
  multipliers any more), and the menu cursor has its own touchpad / gyro sliders. Older settings are converted.
- Survival Mode:
  - its HUD is drawn in the arcade's own score font: one title block at the top for 1-4 players (the round, the
    creatures left in big letters, the shop's messages), the points and the weapon per player, ammo shown once;
  - its own results card at the game over (round, kills, points per player, a new high score's place) instead of the
    story's route map;
  - with 2-4 players a player who loses all lives is out until the next round (no CONTINUE?) and comes back with the
    starting lives and half of their points; the game is over only when everyone is out;
  - only Chapter 1's courtyard is offered, with the creatures coming from the original's own places;
  - a balance pass: a smoother round curve, adjusted weapon damage, the Magician's Hand at 8000 points;
  - no longer labelled "Very Experimental / Proof of Concept": no tag line in More Modes, no notice when a game starts.
- The 2D layer (HUD, title, cards) is drawn sharp at 768 lines and more (#43), not blurred by filtering.
- The lives "x N" beside the torch (more than 5 lives) is smaller and tidier (#25).

### Fixed
- No crash at exit while the next chapter's world was still loading.
- CPU teammates (and The Typing of the Dead 0) now recognise every creature, thrown thing and item in the packaged
  game too: the names they sort objects by are built into the program (the packages had no way to find them).
- The Magician's Hand now explodes where its fireball meets something (it flew on and burst out of reach when the shot
  missed a creature: no damage); every creature within the blast takes damage, less toward its edge.
- Setup: the install searches folders as deep as the files check does (files 5-6 folders down passed the check but
  were not installed).
- Gallery: Neopetit's arcade look has its texture again.
- "Play from here" with a PC game whose menu pictures cannot be read now makes The House of the Dead ReWrithe.exe too (#13).
- The main menu's live background follows Smooth Motion too (#27), and frame pacing with V-Sync is even (no repeated
  picture every ~0.4 s on a 60 Hz display).
- More Modes and Extras open with the SKIDMARX cheat on (#44).
- The touchpad / gyro cursor keeps the controller's button prompts (#40).
- Online, 4 players on two PCs: Edge Reload works for each PC's second player too.
- Entering a game with Mouse Sensitivity not 100 % always starts with the mouse's relative mode off (#31 follow-up).
- The Language page's rows fit in every language.
- Correction to the 1.2.0 notes: Attract Gore brings back both dead researchers in the sewer (two bodies, each with
  its blood pool), not one.

## [1.2.0] - 2026-11-03

### Added
- Linux, Steam Deck (SteamOS) and macOS packages next to the Windows one. The Linux package runs on glibc 2.31 and
  newer (SteamOS 3, Ubuntu 20.04+, Mint 20+); the macOS one is a universal app (Apple silicon and Intel, unsigned:
  right-click > Open the first time). The install steps are in each package's README.
- Survival Mode (More Modes > Survival), **Very Experimental / Proof of Concept**: endless rounds that keep getting
  harder, points for hits and kills to spend between rounds (ammo, the SMG, a life, perks), reloading by hand, three
  lives, its own high scores. Expect rough edges.
- Two built-in mods (Options > Mods, off by default): Rainbow Blood (#8: all the blood, the wounds and the blood marks
  cycle through the colours, with speed and style settings, optionally the HUD and crosshairs too) and Big Head (#10:
  big heads on the creatures, the bosses and, by default, the people too; also in the Gallery).
- Light guns: Options > Video > Show Crosshairs Off (or Off per player) to play without a crosshair, and Shot Flash
  Size (Small / Arcade / Large; Arcade is the original size at any resolution). CPU teammates' shot flashes follow
  Teammate Crosshair Flashes.
- Settings during play: the pause menu opens the settings.
- Options > Video > Game Gamma and Menu Gamma (#23): brighter (or darker) dark tones for the game and for the menus
  separately; 1.00 is the original picture.
- Options > Video > Transparency (Auto, Arcade Dots, Smooth, Smooth with Dark Edges) for blood splats and puddles, and
  Hit Marks (Arcade Dots or Smooth, #35), with pictures in the menu that show the difference.
- CPU teammates: computer players in the other seats (Easy, Normal, Hard, Expert) that shoot the creatures, the bats
  and the bosses' weak points.
- 16 languages: English plus Arabic, Chinese (Simplified), French, German, Hebrew, Indonesian, Italian, Japanese,
  Korean, Polish, Portuguese (Brazil), Russian, Spanish, Turkish and Vietnamese (most are machine-translated:
  corrections are welcome).
- Lives (#30, #25): Starting Lives and Max Lives as two settings, up to 9 lives (more than 5: one torch and "x N").
- A 1-player game in player 2's seat (#29), as the arcade's 2P start alone.
- Chapter Retry (#5): retry the chapter from the pause menu and after a game over.
- Separate stick, gyro, trackpad and mouse sensitivities (#36).
- Gallery: the blood options (Blood Color, a custom colour, Rainbow Blood, Blood Particles) and each body part's
  damage and part-loss models, on their own panels.

### Changed
- The menus' text stays where it belongs: long labels in More Modes fit their buttons (smaller or on wider buttons),
  the classic menu's long lists no longer run into the help line, the Gallery's top hint wraps above the stage, its
  Viewer / Blood / Damage tabs are bigger and easier to point at, and the bosses' weak-point picture no longer covers
  the settings under it or cuts the description short.

### Fixed
- Gallery (#4): the creatures' names corrected and the missing ones added (Ebitan A / B / C, Neopetit 2 / 3, Parlor,
  Devilon and others; the fish is an item). With Rainbow Blood the bosses now change colour too (the Chariot without
  its armour, the Hermit), and the pale pink wound stripes (Harris's chest and arms) cycle with the rest.
- The hit screen shake is drawn again (#35).
- The ending (#34, #7): the cut-scene bars and the ranking card's black bands go away when the ending starts; the
  staff roll is centred, and in widescreen only its right side is black.
- The shot flash stayed glued to the screen with Smooth Motion (#22).
- The mouse stayed locked in the middle of the window after a restart from the game over (#31).
- Red specks in some arcade colours (#28).
- PC models: the punch's hit mark is the PC's own splat, not claw marks (#9).
- PC sound: the chainsaw and electric sounds popped (#3).
- Setup: importing loose arcade ROM files (a folder or an unpacked archive) found only 4 of the 29 files.
- Attract demo: fully uncensored as on the 1998 PC with Attract Gore (the default): the sewer researcher and the
  blood pool in the prologue are back, and the prologue's hostage close-up uses the PC's camera. Off plays Revision A.
- Gameplay > Edge Reload works in PC Mode too (#42), reloading to the character's full load.

## [1.1.0] - 2026-11-02

### Added
- A new setup: Install to (any folder you pick; not Program Files) > Game files > Options > Install > Play.
- Game files: drop a zip, a folder or a CD image (.iso, .bin / .cue) on "Arcade ROMs" and "PC game", or click to
  choose. Each is checked at once: green (good), yellow (accepted, with a note) or red (and why, e.g. "This is the
  Saturn version", "This is the PC demo", "SPRITE\SPR.RBH is missing"). A zip holding a CD image works too, and so do .7z / .rar archives. For a CD image, choose its .cue file.
- CD images: the disc's music tracks are copied too (as Music\TrackNN.wav), so the CD music plays without ripping it
  yourself.
- The European CD's BIGGER.VMC (5 bits differ) is turned into the US file when installed.
- Install copies the game and only the files it needs (the 29 arcade ROM files, the PC game's files, the CD music if
  you want) into its folder, so it no longer needs your originals. Desktop shortcut, Start menu entry and Add to Steam
  are options.
- Uninstall from Windows' Apps & features (no administrator needed). It asks before deleting your settings and
  high scores.
- Playing without installing still works: unzip and start, then "Play from here".
- Auto-update: when a new version is out, the game shows what changed and offers Update / Not now. Update downloads
  it, checks it against the release's SHA-256 sums and installs it; your settings and game files are kept.
- What's New: shown once after an update, and in Options > System > What's New.
- Options > System > Repair / Change Files: the setup's Game files page.
- Options > Gameplay > Edge Reload: as The House of the Dead 2, moving the mouse crosshair onto the screen's edge
  reloads, no shot needed (off by default).
- Video > Hit Sparks / Gun Muzzle Flash / Blood Particles: On / Off (for clean recordings).
- Gallery > Cut-scenes: the Hangedman's, the Hermit's and the Magician's defeats; Free Cam has a slow mode
  (C / Back), hotkeys 1 / 2 / 3 for the switches and H to hide the key hints; a scroll bar on the list.

### Changed
- The setup window replaces the small "Auto Run" style window of v1.0.0, in the 1998 PC version's grey Windows style.
- Your own files are only read: the setup always builds a new copy, never installs into a folder that already has
  files in it, and the uninstaller removes only what the setup copied.
- The package has a CHANGELOG.txt (this file).

### Fixed
- "155 of 156" PC files: a patched THOTD.EXE (music fix, no-CD, Windows fixes) is accepted. An unpatched 1998 PC copy
  is still recommended. A backup of the original next to it (THOTD.EXE.orig or THOTD.EXE.bak) is used too.
- The setup names the file that is missing or wrong (all of them are in settings\hotd.log).
- The CD music is optional and never part of the check; without it the main menu plays the arcade's own song.
- "BIGGER.VMC is wrong", scrambled menu text, a black blob for a cursor: PC files of another version (the Japanese
  release, many "RIP" copies) are accepted with a short note and read correctly. A damaged file no longer draws
  garbage: the simple menu is used instead.
- A missing sound file (SOUND\O_*.RBH) is only a note: that one sound stays silent.
- A PC game one or more folders down: the main menu shows again (it went straight into the game before).
- The setup tells a SEGA Saturn disc apart from the PC game.
- PC soundtrack: the title and boss songs were swapped with rips of the US CD (its tracks 2 and 6 are the other way
  round); they are put back in the game's order by themselves.
- Borderless: pushing the mouse against the screen's bottom edge reloads again (off-screen reload).

### Known issues
- Free Cam's slow mode is awkward: pressing E while rotated, and looking straight down.
- The mouse crosshair can get stuck after a restart with it off the screen: being looked into.
- Windows only for now: Linux / SteamOS and macOS builds come in an update.

## [1.0.0] - 2026-10-31

### Added
- The whole game, Chapters 1-4 and the ending, from your own arcade ROMs (MAME's "hotd", Revision A) and 1998 PC game.
- Arcade mode for 1-4 players with the arcade's (1997) or the PC's (1998) models.
- PC Mode and Boss Mode with the 1998 PC's rules; Chapter Select; High Scores with name entry.
- Two menu styles: the 1998 PC's menu and a widescreen "Remake" menu.
- Online co-op for up to 4 PCs (LAN or internet, a share code, encrypted).
- Mouse, keyboard, gamepads (gyro and touchpad aim), light guns and touch screens.
- Widescreen 16:9 / 16:10 or 4:3, any monitor's refresh rate, the arcade's 57.5 Hz or 60 Hz.
- CRT filter, crosshairs (built-in or your own), blood colour, Sonic Mode, mods, Add to Steam, a Model Viewer.
- Languages: English, Korean, Japanese, Arabic, Hebrew (machine translations).
- Update check: the game tells you when a new version is out.

[1.1.0]: https://github.com/TawhidI-602/The-House-of-the-Dead-ReWrithe/releases/tag/v1.1.0
[1.0.0]: https://github.com/TawhidI-602/The-House-of-the-Dead-ReWrithe/releases/tag/v1.0.0
