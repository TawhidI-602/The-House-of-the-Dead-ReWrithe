# Android phone / tablet

Worker "mobile", 2026-12-17. The game on an Android phone or tablet (arm64-v8a, Android 9+, OpenGL ES 3.0), with touch
controls. **Status: the APK builds and its contents are checked; it has never run on a device** (no phone was
connected while it was made). The Meta Quest build is separate (docs/quest.md). iOS: not planned.

## No game data in the app, ever

The APK holds only the game's own program and its `data\` folder (fonts, menu pictures, translations). **No ROMs, no PC
game files, nothing extracted from them, no converted or cached game assets.** You supply your own legally obtained
copies, and the app checks them the same way the desktop game does:

- the arcade ROM set: MAME's `hotd` set, revision A (`hotd.zip`);
- the 1998 PC game's files (`THOTD.EXE` and the rest of an installed copy).

Nothing is downloaded and nothing from your files leaves your device. Anything the game makes from your files (settings,
scores, caches) stays in the app's own folder on your device.

## Install

1. Build the APK (below) or take one from a release; enable "install unknown apps" for your file manager / browser, or
   use `adb install -r HOTD-ReWrithe-android-<version>-debug.apk` (USB debugging on).
2. Start **HOTD ReWrithe** once. It shows "needs your own game files" and makes its folder.
3. Copy your files to `Internal storage/Android/data/com.tawhid.hotdrewrithe.phone/files` (a PC's file browser over USB
   with "File transfer"; on Android 11+ the phone's own Files app cannot open `Android/data`, use the PC, or
   `adb push`):
   - `hotd.zip` right there (a different zip name works when it is the only zip);
   - your 1998 PC game's folder (with `THOTD.EXE`) into `pc` (or a `.zip` of it).
   Within 3 seconds the menu comes. No storage permission is asked: that folder is the app's own.
4. If it fails, send back the text on the screen and `settings/hotd.log` from that folder.

## Controls

- **Aim and shoot:** tap. A tap is a mouse click at that point: the shot goes where you tap (the first finger is the gun).
- **Reload:** the arcade reloads by shooting off the screen. With Options > Aspect at 4:3 or 16:10, tap in the black bars;
  in widescreen (the default, the whole window is the picture) put a **second finger** down anywhere (a two-finger tap).
- **Start / Pause:** the buttons at the top right in play. Start joins player 1 (the keyboard's Start key); Pause opens
  the game's own pause menu, which you use by touch too. The button's finger never fires a shot.
- **Menus:** tap to select and confirm; the **Back** button (top left) and Android's own Back are Escape.
- More fingers never make more players: only the first finger aims. A gamepad or a Bluetooth mouse / keyboard works as on
- **Reload methods** (Options > Gameplay, Touch rows; independent, combine them as you like):
  1. *Touch: Off-screen Reload* (on by default): a tap in the black bars (Aspect 4:3 / 16:10) or a second finger down
     anywhere reloads, as the arcade's off-screen shot. Off: a tap in the bars does nothing.
  2. *Touch: Reload Button* (off): a RELOAD button in the bottom right corner; its finger never fires a shot.
  3. *Touch: Edge Reload* (off): as The House of the Dead 2's border reload, a tap on a thin strip (4 % of the width) along
     the left or right edge reloads instead of shooting. For players who fill the screen; the strip is thin so creatures
     near the edge stay shootable.
- **Picture:** Fill (the whole screen is the picture: Aspect "widescreen") is the default on a phone.
- **Gamepads and mice:** whatever SDL gives on Android works without special code: Bluetooth / USB gamepads and a
  Bluetooth / USB mouse (as on the desktop: Options > Controls; a mouse-type light gun that shows up as a mouse is a mouse;
  nothing was tested on a device).

## Menu zoom (phone, 2026-12-17)

On a phone (touch UI on, window up to 1300 px high) the menus are shown larger so a finger can hit a row: the same
pages, not a new layout. The page is laid out in a narrower logical canvas (the width the zoomed window shows: 640 to
about 700 units) and drawn `zoom` times larger; the zoom is chosen per page so its rows are 110 px of a 1080 px high
screen (about 7 mm on a 6.5 inch phone): main menu rows (32 units apart) 1.53, the Options lists (26 units apart) 1.88.
Pages of wide paper rows (main menu, Story, More Modes, Extras) are capped so the whole page, logo included, fits the screen (zoom ~1.32, rows ~95 px); slim lists scroll.
Measured at 2400 x 1080: main menu rows 72 -> 95 px, Options rows 58 -> 110 px, the pause menu about 110 px.

- **Scrolling:** a page that does not fit scrolls by dragging a finger; a tap (a move under about 2 % of the screen's
  height) presses the row it landed on. A drag the view cannot follow (it is at its end) goes to the page's own list as
  the mouse wheel, so a long settings list scrolls. A page starts with its rows in the middle (a long one: at its top,
  under the BACK button); the keyboard / pad moving the focus scrolls the view to it.
- **Hit test:** one transform (`game/menu_zoom.h`, `Hud::pictureRect`) draws the menu and turns a finger's place into the
  menu point, so a tap lands on the row drawn under it (`hotd_unit menuzoom`).
- **Pause menu:** drawn the same way (rows about 110 px); a tap on an item uses the same view (`Hud::pauseUnits`).
- **Plain (not zoomed):** the splash, Character Select (its cells are big enough, its tabs stay on the screen), the Gallery's model views (3D stage), the Firing Range, tablets (windows 1300+ px
  high) and the desktop (touch UI off: bit for bit the old drawing). `HOTD_MENU_ZOOM=0` turns it off for comparing.
- **Limits:** the Remake menu's side art and the corner prompts (Quit / Accept) are cropped or off screen at the zoom;
  the on-screen BACK button (top left) covers a little of a page's top left corner, a long page starts below it.

## Performance defaults

On the first start only (a `launcher.ini` is made when none is there; change anything in Options afterwards): 60 fps game
and menus (a 120 Hz screen draws twice for no gain), the live attract behind the menu off. The picture is drawn at most
1080 px on its shorter side (a tablet's native 1600 px is scaled up by the system). The CRT filter is off by default.

## Building

Same needs as docs/quest.md "Building the APK" (the Android SDK / NDK in `private\deps\android-sdk`, the debug keystore
`private\deps\android-debug.keystore`, a JDK), but no OpenXR loader.

    powershell -ExecutionPolicy Bypass -File tools\make_android_apk.ps1            # build and package
    powershell -ExecutionPolicy Bypass -File tools\make_android_apk.ps1 -NoBuild   # package the last build again

Result: `build-android\HOTD-ReWrithe-android-<version>-debug.apk`. Package `com.tawhid.hotdrewrithe.phone` (installs beside
the Quest build). CMake: `-DHOTD_PHONE=ON` (touch controls, no VR).

## Untested / limits

- Nothing ran on a device: touch feel, the buttons' size and place, the 1080 px surface, audio (SDL's Android audio, as the
  Quest), thermal throttling, a 120 Hz screen's pacing.
- The touch rules are unit-tested (`hotd_unit touch`: the tap's aim in widescreen and the 4:3 / 16:10 black bars, the
  buttons, the fingers); the desktop can try the same controls with `HOTD_TOUCH_UI=1` on a touch screen.
- Experimental modes are off in the APK, as in every release package.
- **Menu rows:** see "Menu zoom" above (they were 72 px, 4.5 mm, before it). The on-screen buttons (Start / Pause / Back) are
  12 % of the screen height (about 8 mm). A tablet is fine without the zoom.
