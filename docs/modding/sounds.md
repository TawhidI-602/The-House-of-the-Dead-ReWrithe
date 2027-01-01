# Sounds and voices

[Modding Guide](../modding.md) > Sounds and voices

**What it changes.** Every sound effect and voice line, by the **PC cue number**: the 1998 PC's sound bank (and its
`O_*.RBH` voice lines) and, through the cue each arcade code maps to, the arcade board's effects too. **How the game
uses it.** When the game plays cue N, the highest enabled mod that has `cueN` plays its file instead. Heard on your PC
only: online co-op needs no matching.

## Where the files go and what they are called

```
mods\sounds\<mod>\
    mod.ini                  optional
    sounds\
        cue<N>[_label].wav | .ogg      the PC cue N (the export names its files this way)
        code_<hex>[_label].wav | .ogg  one arcade sound code (wins over the cue it maps to)
        cue<N>.remap                   one line, game:<M>: the game's own cue M plays instead (no file needed)
```

`sounds\` replaces one sound per file, named by the PC cue number the export's `sounds_index.tsv` lists
(`cue12_sample7.wav` or just `cue12.wav`). The arcade board's effects have a PC cue too (the game maps each arcade code
to one), so a replacement is heard in arcade mode as well; to replace an arcade code by itself, name it
`code_A01404.wav` (the code wins over its cue). Formats: PCM `.wav` (8, 16, 24-bit or float, any rate, mono or stereo)
and `.ogg`. The sound keeps the game's rules for that cue: it loops where the original loops and the game's stop cues
end it; its loudness is the file's own, then the Sound Effects volume.


| What | Rule |
|---|---|
| Effects and voices | `sounds\cue<N>.wav` (the export's `sounds_index.tsv` lists each cue, what it plays and its length) |
| One arcade code only | `sounds\code_A01404.wav` |
| Formats | PCM WAV (8, 16, 24-bit or float, any rate, mono or stereo) and OGG; stereo is mixed to mono |
| Long audio | Not streamed: use [music](music.md) for anything long |
| Loudness | The file's own, then the Sound Effects volume |

## Tutorial: a new handgun sound

Goal: the handgun shot plays your own sound. You need Audacity (free) or any editor that saves WAV or OGG.

1. **Export the sounds**: `bin\hotd.exe --export-all C:\work\export`. Open `C:\work\export\sounds_index.tsv`: one line per
   PC cue, with what it plays and its length. The handgun shot is **cue 30**; the files are `C:\work\export\sounds\cue30_sample....wav`.
2. **Make the mod folder** `mods\sounds\my-sounds\sounds\`.
3. **Make your sound** (or edit the exported one in Audacity) and save it as `cue30.wav` (or `cue30_handgun.wav`: anything after
   `cue30_` is a label) into that folder. Any rate, 8 / 16 / 24-bit or float, mono or stereo.
4. **Start the game**: a new mod is On (the console says `mods: audio: 1 sound(s) by cue, 0 by code, 0 song(s)`); every handgun shot is your sound (in arcade mode too: each arcade sound code plays
   through the PC cue it maps to).
5. **Read `mods.log`**: under `[my-sounds]  ON`: `changes:  sound cue30  <- cue30_handgun.wav`. A file the game cannot read is
   named in a `PROBLEM:` line and the game's own sound plays.

To replace one arcade sound code only, name the file `code_A01404.wav` (the code wins over its cue). To make a cue play another
of the game's own sounds without any file, put `game:249` in `cue30.remap` (the Example: Sound and Music mod shows it).

## Limits

- The arcade board's own samples are not exported (the board makes them); they are replaced through the PC cue they map to, or by `code_<hex>`.
- Sounds are mixed as 16-bit mono at the file's rate.
- Online co-op: nothing to match.

## Troubleshooting

| `mods.log` says | Meaning |
|---|---|
| `changes: sound cue<N> <- file` is missing | The name does not match `cue<N>` or `code_<hex>` (a digit or prefix typo), or the folder is not `sounds`. |
| `not a file this folder uses` | The extension is not `.wav`, `.ogg` or `.remap`. |
| the file is listed but you hear the original | A higher mod has the same cue (the log names it), or the file failed to load (a line says so and the game's own sound plays). |

## Civilian voices

A sound mod can give HOTD1's researchers their own voices. Only the sound and its caption change: the game, its random
draws, replays and online co-op are the same with and without the mod. The files are named by a code of the game's
own, `sounds\code_A0E0<voice><role>[_label].wav` (or `.ogg`):

| Digit | Values |
|---|---|
| voice | `0` a young man, `1` an old man; `2`, `3` women. A civilian's body picks it: men of type 17, 20, 21, 22, 49 = `0` (young), 19 = `1` (an old man in the HOTD2 pack); women of type 23, 26 = `2`, 25, 27 = `3` |
| role | `0` call for help, `1` hurt or death, `2` thanks, `3` thanks while handing over an item (without this file: `2`) |

A role without a file keeps the game's sound. Beside a thanks file, a `.txt` of the same name (one line of UTF-8) is the
caption shown in place of the game's "Thank you!! Take this."; it is translated as any other text
([translating](../translating.md)). Cries the game gives no caption get none. Cries the cut-scene event scripts play
by themselves and the voice lines that tell the story are not covered. Code: `src/game/civ_voice.cpp`.
