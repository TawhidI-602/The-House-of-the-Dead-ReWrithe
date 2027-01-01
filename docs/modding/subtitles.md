# Subtitles (cut-scene captions)

[Modding Guide](../modding.md) > Subtitles

**What it changes.** The captions of the cut-scenes and voice lines: for any caption its text, start, end, size and place,
in any language. **How the game uses it.** Options > Gameplay > **Subtitles = Custom** (the default) reads a subtitle file
named after the language code; where it has no line for a caption, Custom is exactly Original. The full format, the
caption ids and every option: [docs/subtitles.md](../subtitles.md). Draw-only: each PC uses its own file.

## Where the files go

In the order the game looks, first found wins:

1. An On mod: `mods\<category>\<mod>\subtitles\<code>.txt` (share your subtitles as a mod);
2. the settings folder: `subtitles\<code>.txt`;
3. the game's own: `data\subtitles\<code>.txt` (`en.txt` ships: every English caption as shown; copy it and edit the copy).

`<code>` is the language code of Options > System > Language (`en`, `es`, ...). The file is read again within a second
of saving it.

One line per caption: `<event>.<line> [start=..] [end=..] [size=..] [pos=top|bottom|<y>] [hide] = <text>`.

## Tutorial: a bigger caption at the top

Goal: change the first caption of Chapter 1 ("Sophie!?"): different words, larger, at the top of the screen.

1. **Find the caption's id**: start the game with `HOTD_TRACE_SUBS=1` (`set HOTD_TRACE_SUBS=1` in the command prompt, then
   `bin\hotd.exe`). Each caption prints a line such as `subs: frame 2577 show 1.1 ... Sophie!?`: its id is **1.1**.
   (`data\subtitles\en.txt` also lists every English caption with its id.)
2. **Make the mod folder** `mods\sounds\my-subtitles\subtitles\` (any category folder works; a subtitle file goes with the
   voices) and in it `en.txt` (the language's code):

   ```
   1.1 size=150 pos=top = Sophie!? Where are you?
   ```

3. **Start the game**: Options > Gameplay > **Subtitles = Custom** (the default). At the start of Chapter 1's first cut-scene the
   caption is your text, 150 percent size, at the top. A caption with no line in your file stays the game's own.
4. Edit and save the file while the game runs: it is read again within a second.

## Limits and troubleshooting

- Captions only (not the voices: those are [sounds](sounds.md)).
- Unknown options and ids are skipped and printed as `subs: line N: unknown option: ...` on the console.
- To find a caption's id: start the game with `HOTD_TRACE_SUBS=1`; each caption prints `show <event>.<line>`.
