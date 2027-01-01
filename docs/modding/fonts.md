# Fonts

[Modding Guide](../modding.md) > Fonts

**What it changes.** The letters a language is drawn in. The game's own bitmap fonts have the Latin-1 letters; a language in
another script (Korean, Japanese, Chinese, Arabic, Hebrew, Thai, Cyrillic, Greek ...) names a TrueType / OpenType font that
the game draws its text with. **How the game uses it.** `lang.font` in a language file names a file in **`data\fonts\`** (or next to the `.txt`); the other fonts
there are fallbacks for characters the first one lacks. Fonts are loose files, not a `mods\` category.

## Where the files go

```
<game folder>\data\fonts\MyFont-Bold.ttf        TTF / OTF / TTC; the game reads them itself (no hinting)
<game folder>\languages\custom\xx.txt           lang.font = MyFont-Bold.ttf
```

The game ships Noto Sans (Latin, Greek, Cyrillic), KR, JP, SC, TC, Arabic, Hebrew and Thai in Bold (SIL Open Font License,
`data\fonts\OFL.txt`). Language-file keys for fonts: `lang.font` (a comma list = fallbacks), `lang.font_scale` (CJK looks
right near 0.8, Latin / Cyrillic near 0.65), `lang.upper` (0 for scripts that are not plain a-z). See
[docs/translating.md](../translating.md) "Settings at the top".

## Tutorial: a language in another script

1. **Pick a font file** (TTF / OTF) your license lets you use and copy it into `data\fonts\`. (This tutorial uses the one the
   game ships, `NotoSansJP-Bold.otf`, so there is nothing to download.)
2. **Name it in a language file**, `languages\custom\jx.txt`:

   ```
   lang.name = Font Test
   lang.font = NotoSansJP-Bold.otf
   lang.font_scale = 0.8
   Options = オプション
   ```

3. **Start the game** and pick **Font Test** in Options > System > Language: "Options" is drawn in Japanese letters with the
   font. A character the font lacks is taken from the other fonts in `data\fonts\`.
4. **Check it**: `bin\hotd.exe --lang-check jx --lang-shots C:\work\shots` lists `OVERFLOW` texts; the picture files show how every
   screen looks. `lang.font_scale` sizes the letters (CJK looks right near 0.8, Latin and Cyrillic near 0.65).
5. If the font is missing the language list in `mods.log` says `font <name> not found (data/fonts)`.

## Subtitle font (a mod)

A mod can draw the **subtitles** in a font of its own (and a scene mod's captions: [scenes](scenes.md)). Put the TTF / OTF / TTC in
the mod's folder and name it in `mod.ini`:

```ini
[mod]
name = My Subtitle Font
type = textures

[font]
subtitles = fonts\MyFont.ttf
```

While the mod is On, every subtitle is drawn in it (Original and Custom, at every Subtitle Size), white with a dark edge. **A
character the font lacks** (accents, Cyrillic, Greek, Thai, Arabic, CJK ...) is drawn with the game's own fonts, letter by letter,
so every language still shows all its text. The highest On mod with a `[font]` wins. `subtitles: font <file>` on the console says it
loaded; a file that is not in the mod's folder is named in `mods.log`. Check a scene's captions with it:
`bin\hotd.exe --scene <scene mod> --scene-font <font file> --shot-at N --shot-dir <folder>`.

## Limits and troubleshooting

- Check that a font's license allows redistribution before you share a pack with it.
- `font <name> not found (data/fonts)` in `mods.log`'s language section: the file is not in `data\fonts\`.
- Fonts apply to the **menus and language texts**; the subtitles size option draws captions in the same clear font. The arcade's score line font is the game's tile font and is not replaceable.
