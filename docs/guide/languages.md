# Languages, subtitles and the Spanish dub

33 languages, custom subtitles and the 2003 Spanish voices. Back to the [front page](../../README.md).

## Languages (translations)

Options > System > **Language** switches the menus, help lines, Gallery, Jukebox, online pages, the first-run page, the
notes over the game and the cut-scene subtitles to another language (its own page: each language in its own script,
a sample sentence). The first start picks your Windows language when there is a file for it (launcher.ini `lang=`;
`--lang <code>` for one run). Languages are plain text files in `languages\` (drop one in to add or fix a language). English and
32 more come with the game. Arabic, Hebrew and Persian read right to left (joined Arabic letters, mirrored rows and tabs). Most are
**machine-translated (AI) and not yet checked by native speakers**: corrections welcome. The French was improved by a native
speaker, PhobosAnomaly666. Words drawn by the arcade
itself (RELOAD, CONTINUE?, the chapter cards) stay as they are. Anyone can make a language, no programming:
[docs/translating.md](../translating.md) (`--export-lang en`, F5 reloads in the menu, `--lang-check <code>` lists
what does not fit). The bundled Noto Sans fonts are under the SIL OFL.

**Subtitles:** Options > Gameplay > Subtitles (Off / Original / Custom) and Subtitle Size. Custom reads your own
subtitle file (`subtitles\<language>.txt`, any language): each caption's text, timing, size and place
([docs/subtitles.md](../subtitles.md); the idea after Tenome's
[Typing of the Dead EX](https://github.com/Tenome/Typing-of-the-Dead-EX), MIT).

### Spanish (Castilian, Spain: doblaje en castellano)

The 1998 PC game's only official dub, the 2003 Spanish CD, works from **your own** Spanish copy: give it on the
setup's **Extras** page (also Options > System > Repair / Change Files), next to your US / EU PC game. Then, with the
language **Español**:

| What you have | Models | Spanish voices | Spanish signs, chapter / boss cards, HUD words | Blood colors |
|---|---|---|---|---|
| US / EU copy only | any | no (Voice greyed) | no (the menus are Spanish: es.txt) | all |
| US / EU + Spanish copy | PC | yes (Voice: Auto) | yes (the Spanish CD's own pictures) | all (from the US / EU copy) |
| US / EU + Spanish copy | arcade | yes | no: the arcade's textures are English only (a note says so) | all |
| Spanish copy as the only PC game | PC | yes | yes, in every language (it is the only copy) | red, green, custom (blue / purple / yellow show red) |

Voice: Auto (follows the language), English or Spanish, in every mode and with the arcade sound board too. Reload
Voice On / Off (the Spanish release has no "Reload!") works with every copy. The Typing of the Dead 0's words stay
English. Every combination: [docs/spanish.md](../spanish.md).
