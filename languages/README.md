# Languages

Every language is one text file: `<code>.txt` (for example `ko.txt`). The game lists them in Options > System > Language,
each by its own name.

- **Edit a copy in `languages\custom\`, not the shipped file.** An update of the game replaces the files in this folder, but
  never `languages\custom\` (the game makes it with its own README.md). Copy `th.txt` into `custom\`, fix it there, press F5 in
  the menu: the `th.txt` in `custom\` is the Thai the game uses. `custom\` is looked at first.
- **Add a language:** copy `en.txt` (or any language you know) into `languages\custom\` under a new name, for example
  `my-language.txt`, translate the text after each ` = `, set the `lang.name = ` line to the language's own name, and start the
  game. Machine translations are welcome: players can open the file and fix it. (A file dropped straight into this folder
  works too, but an update may remove it, so use `custom\`.)
- A line that is left out or empty falls back to English. A broken line is skipped and listed in `mods.log` in the settings
  folder (Options > Mods > Open Mods Log): the game never stops for a bad language file.

The whole format (placeholders, fonts, right-to-left) is in `docs/translating.md`.
