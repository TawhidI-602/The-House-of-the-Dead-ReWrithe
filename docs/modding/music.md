# Music and the Jukebox

[Modding Guide](../modding.md) > Music

## The easy way (no mod needed)

1. Put your songs (`.mp3`, `.ogg` or 16-bit `.wav`, any name) in the **Custom Soundtracks** folder of the game folder
   (beside `mods`). A whole soundtrack can go in as a folder. **Options > Audio > Open Custom Soundtracks Folder** opens it.
2. In **Options > Audio**, pick a song for **Chapter 1 Music** .. **Chapter 4 Music**, **Boss Music** (the Chariot, the
   Hangedman and the Hermit), **Magician Intro Music**, **Magician Music** or **Ending Credits Music**. It plays
   at once. **Default** is the game's own song.

The list has a tab for each game (**HOTD1**, and **HOTD2** while a HOTD2 music mod is on) and one for your files
(**Custom**). Left / Right, Q / E or a pad's shoulder buttons turn the tabs. Songs have their official titles; the line at
the bottom says where the game plays each one.

Only that song changes: the title, game over, clear and name entry songs stay. A pick wins over a mod's `track<NN>` and is
heard on your PC only. In Survival the chapter's song is your pick too (an arena with its own music keeps it). A song
that is gone or cannot be read shows "(missing)" on its row and the game's own plays.

The rest of this page is for mods that replace songs by CD track number.

**What it changes.** The CD tracks: the PC game's songs (your own rips of the CD), the arcade board's songs (each mapped to
a track, as the PC game does), the menu music and everything the **Jukebox** (main menu) plays. **How the game
uses it.** `music\track<NN>` replaces CD track NN; the board stays silent for a song whose track you replaced. Heard on
your PC only.

## Where the files go

```
mods\music\<mod>\
    mod.ini                  optional
    music\track<NN>[_label].ogg | .mp3 | .wav       CD track NN (any length, any rate)
    music\track<NN>.remap                            one line, game:<M>: track M's song plays instead
    music\ch<C>_track<NN>[_label].ogg | .mp3 | .wav  the same, but only in Chapter C (1-4)
    music\menu[_label].ogg | .mp3 | .wav             the main menu's song, while Options > Audio > Menu Music is Default
```

Name the files by the **PC CD's numbers** (the export's `music_index.tsv` lists the tracks the game found). The Saturn
disc's numbering follows Options > Gameplay > Advanced > Music Numbering; a mod always uses the PC CD's numbers. The Jukebox
plays your files too. To get an arcade board song as a file, `hotd --jukebox-test <folder>` records the Jukebox as WAVs.

**Which number is which song.**

| File | Where it plays |
|---|---|
| `track02` | Title screen (and the Magician's making in Chapter 4) |
| `track03` | Chapter 1 |
| `track04` | Chapter 2 |
| `track09` | Chapter 3 |
| `track12` | Chapter 4 and the main menu (unless a mod has a `menu` song or Options > Audio > Menu Music says otherwise) |
| `track06` | The Chariot, the Hangedman, the Hermit |
| `track10` | The Magician |
| `track05` | Game over |
| `track07` | Chapter clear |
| `track08` | Ending and credits |
| `track11` | Name entry, High Scores |

**One track, two places.** The game uses some songs twice: track 2 is the title song and, in Chapter 4, the song as Dr.
Curien's Magician comes up. `ch4_track02_my-song.wav` plays only there; `track02` everywhere else.

**Where a song loops.** A song plays again from its start. A WAV can go back to a later point (after its opening): save the
loop in the file (the standard `smpl` chunk, one forward loop; most audio editors call it a loop or a sampler loop). After the
loop's end the song goes on from the loop's start.

## Tutorial: a new song for track 3

Goal: CD track 3 (and the arcade song mapped to it) plays your own music.

1. **See which tracks the game knows**: `bin\hotd.exe --export-all C:\work\export` and open `C:\work\export\music_index.tsv`
   (the number is the CD track). The songs are your own rips: the export never copies them.
2. **Make the mod folder** `mods\music\my-songs\music\`.
3. **Save your song** there as `track03.ogg` (or `.mp3`, `.wav`; `track03_my-song.wav` works too). Any length, any rate.
4. **Start the game**: a new mod is On (the console says `mods: audio: 0 sound(s) by cue, 0 by code, 1 song(s)`). The song plays where track 3 plays, and in **Extras > Jukebox**.
5. **Read `mods.log`**: under `[my-songs]  ON`: `changes:  song track3  <- track03_test.wav` (the line spells the number
   without its zero).

To hear an arcade board song as a file first: `bin\hotd.exe --jukebox-test C:\work\jukebox` records the Jukebox as WAV files.

## A HOTD2 mod's own song list (the Jukebox's HOTD2 tab)

A HOTD2 mod (its pack's characters or `[mod] franchise = HOTD2`) can list its songs as they are, apart from the HOTD1
tracks they replace: a `jukebox\` folder in the mod holds the song files (`.wav`, `.ogg`, `.mp3`) and an optional
`jukebox\songs.ini`, one line per song:

```
; <file> = <title> | <where it plays>
ST1_AR.wav = Tragedy Again (arcade) | Chapter 1, A Prelude
```

The HOTD2 tab lists them in the file's order with those titles (the right column: the file's name, the line under the
bar: where it plays, the file and a WAV's length), then any other song file of the folder by its name. A mod with a
`jukebox\` folder is not listed again by its `music\track<NN>` files (those still play on HOTD1's tracks); a mod without
one is listed by its tracks, titled by their labels (`track03_Chapter_1.wav`: "Chapter 1").

## Limits

- The songs themselves are never in the export: they are your own rips.
- A file that cannot be read is logged and the game's own song plays.

## Troubleshooting

| `mods.log` says | Meaning |
|---|---|
| `changes: music track<NN> <- file` is missing | The file name is not `track<NN>`, or it sits outside `music\`. |
| the original plays | A higher mod has that track, or the file failed to decode (a line names it): re-save as OGG. |
