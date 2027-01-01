# Splash screens

[Modding Guide](../modding.md) > Splash screens

**What it changes.** The start-up picture (GitHub #83) shown instead of the built-in one. **How the game uses it.** The
highest enabled mod with `type = splash` supplies `splash.png` (and optionally `logo.png`) at start-up.

## Where the files go

```
mods\gameplay\my-splash\     (a mod.ini with type = splash; also in the settings folder's mods\)
    mod.ini
    splash.png             the picture shown in the title art's place (or splash.jpg / splash.jpeg)
    logo.png               optional: the picture shown in the SEGA logo's place (or logo.jpg / logo.jpeg)
```

```ini
[mod]
name = My Splash
author = you
type = splash
```

- Switch it On in **Options > Mods** (its row says Splash screen); it is used from the next start. With several On,
  the highest in the list wins. Off (or no mod): the game's own splash, unchanged.
- **Any size** (up to 4096 x 4096 for a PNG, 8192 x 8192 for a JPEG): the picture is fitted to the window at the
  window's resolution (up to 1440 lines, as the menus), its shape kept, black bars where it does not fill it, in both
  menu styles. A 3840 x 2160 picture fills a 16:9 screen.
- **PNG**: any non-interlaced PNG (transparent parts show black). **JPEG**: baseline JPEGs (what most programs save by
  default); a progressive JPEG is refused with a message in the log: save it again as a baseline JPEG or a PNG.
- The splash shows at start-up with Title / Attract on, the Remake menu style or PC Start-up Screens on, as before; a
  splash mod On shows it in any case (the SEGA logo or your `logo.png` first, then your `splash.png`; a key or click
  skips each). The Remake style's boot, which shows only the logo, shows your `splash.png` after it too. `--auto-start`
  and the other quick starts skip the splash, as they always did.
- The log says which picture was read: `[mods] splash screen: splash.jpg 3840 x 2160`.
- **Use only a picture you may share.** The project ships no splash art of its own beyond the PC game's and never
  includes AI-made art; a mod made from SEGA's artwork or logo is yours to keep, not to pass around.

## Tutorial: your own start-up picture

1. **Make a picture** any size up to 4096 x 4096 (PNG) or 8192 x 8192 (baseline JPEG), for example 1920 x 1080.
2. **Make the mod folder** `mods\gameplay\my-splash\` with the picture as `splash.png` and this `mod.ini`:

   ```ini
   [mod]
   name = My Splash
   author = you
   type = splash
   ```

3. **Start the game**: Options > Mods shows the mod On (its row says Splash screen). At the next start the game shows the
   SEGA logo, then your picture instead of the title art; a key or a click skips each. With `--auto-start` the splash is skipped.
4. **Check it**: when the menu starts, `hotd.log` (settings folder) says `[mods] splash screen: splash.png 1280 x 720` (the picture was
   read). The picture itself can be drawn without a window: `set HOTD_FE_SPLASH=C:\Games\HOTD ReWrithe\mods\gameplay\my-splash` (the full path) and
   `bin\hotd.exe --frontend-screen 124 --frontend-shot out.png` writes the title screen with your picture in it.
