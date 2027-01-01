# Languages (translations and fixes)

[Modding Guide](../modding.md) > Languages

**What it changes.** The game's own texts: menus, help lines, the Gallery, the Jukebox, online pages, notes over the game
and the cut-scene subtitles' words. **How the game uses it.** Language files are plain text, `languages\<code>.txt`, one
`English text = your text` line each. Languages are **not mods** (no `mod.ini`, no row on the Mods page): they have their own top-level
folder next to `mods\`. The full guide (the file format, placeholders, right-to-left languages, the shipped languages) is
[docs/translating.md](../translating.md); this page is the short version and the way to fix a shipped language.

## Where the files go

```
<game folder>\
    languages\             the shipped languages (an update replaces these files)
    languages\custom\      YOUR files and fixes: searched first, never replaced by an update
    data\fonts\            fonts for scripts the game's own letters lack (see Fonts)
```

A file in `languages\custom\` with the code of a shipped language (`ko.txt`) **replaces** it; any other name **adds** a
language. Older places (`data\lang\`, the settings folder's `languages\`) are read after `languages\`.

## Tutorial: add a language, then fix one

1. **Start from English**: `languages\en.txt` (it ships; `bin\hotd.exe --export-lang en` writes it again with every text of
   your build).
2. **Add a language**: save a copy as `languages\custom\xx.txt` (UTF-8) and keep only the lines you translate:

   ```
   lang.name = Test Language
   lang.english = Test
   Options = OPTIONS (TEST)
   Start = START (TEST)
   ```

3. **Start the game**: Options > System > **Language** lists **Test Language (Test)**; pick it and the main menu says what you wrote
   (a line you left out shows in English). Edit the file and press **F5** in the menu: it reloads at once.
4. **Check it**: `bin\hotd.exe --lang-check xx` draws all 298 menu screens in your language and prints which texts are too wide
   (`OVERFLOW`) and which keys are not translated (`MISSING`); `--lang-shots C:\work\shots` also saves each screen as a picture.
5. **Fix a shipped language**: copy `languages\ko.txt` to `languages\custom\ko.txt` and edit that copy: the file with the same
   code replaces the shipped one, and an update of the game never touches `custom\`.
6. **Read `mods.log`**: its `Languages (languages\):` list shows `language "xx" (Test Language), 2 texts`.

## Limits

- Texts left out show in English. A text the game builds from parts needs its `{placeholder}` pattern (translating.md).
- Words drawn as pictures (RELOAD, HOLD YOUR FIRE ...) are 2D sprites: replace them with a [HUD mod](hud.md) (a mod's `lang\<code>\` folder is for a language's own pictures, translating.md "Pictures with words").
- Thai, the Indic scripts, Khmer, Myanmar and Sinhala need shaping the game does not do yet.

## Troubleshooting

`mods.log` lists every file of `languages\` with its code, name, number of texts and the first bad line. A line that is
not `key = text` is skipped; a missing key falls back to English; the code in a file name that is taken by an earlier folder
is reported (`the code "ko" is taken by a file in an earlier folder`). `hotd --lang-check <code>` lists texts that do not fit
(`OVERFLOW`) and keys not translated (`MISSING`); F5 in the menu reloads.
