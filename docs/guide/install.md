# Install, update and fix problems

Windows, Linux, Steam Deck and macOS, updates, shortcuts, Steam, and what to do when something goes wrong. Back to the [front page](../../README.md).

## Windows

1. Download the release zip (`hotd-rewrithe-v1.5.0-win64.zip`, GitHub Releases) and unzip it anywhere.
2. Double-click `HOTDReWritheSetup.bat`. The setup window opens:
   - **Install to**: the folder for the game (default `C:\Games\HOTD ReWrithe`; anywhere you like, but not Program Files).
   - **Game files**: drop your **Arcade ROMs** (MAME's `hotd` set, **Revision A** only) and your **1998 PC game** on
     the two boxes, as a zip, a folder or a CD image (`.iso`, `.bin` / `.cue`), or click a box to choose. Each is
     checked at once: green is good, yellow is accepted with a note, red says why not ("This is the Saturn version",
     "This is the PC demo", "SOUND\GAMESNDS.RBH is missing" ...).
   - **Options**: Desktop shortcut, Start menu entry (both on), Create a VR shortcut (off; [How to play in VR](vr.md#how-to-play-in-vr)),
     Add to Steam, import the CD music (`TrackNN.ogg`).
   - **Install**: copies the game and only the files it needs (the 29 ROM files, the PC game's files, the music)
     into the folder, so your originals are not needed any more. Or **Play from here** without installing.
   - **Play**. From then on start the game with its shortcut; it opens at the main menu.
3. Uninstall: Windows Settings > Apps > Installed apps > The House of the Dead: ReWrithe (no administrator needed). It
   asks before deleting your settings and high scores.
4. Change the game files later: Options > System > Repair / Change Files. What changed in a version: Options > System >
   What's New (also shown once after an update).
5. Something missing? The Game files page says what and why; details in `settings\hotd.log` (a crash also leaves
   `settings\crash-<date>.txt`: attach both to a bug report, never game files).

Portable use still works: put the ROM zip in `data\arcade`, the PC game in `data\pc` and the music in `data\music` of the
unzipped folder, and start `bin\hotd.exe`: with the files found it goes straight to the menu. (`HOTDReWritheSetup.bat`
always opens the setup.)
An **unpatched** 1998 PC copy is recommended; a patched THOTD.EXE or PC files of another version (the Japanese release, repacks) are accepted with a
note. The mouse is the gun (left shoot, right reload).

> **If your PC copy does not pass the check, try another one.** Copies of the 1998 PC game differ: the US and the
> European releases work best (a CD image: choose its `.cue`). When the setup says a file is missing or damaged, that
> file is missing or damaged in the copy itself, wherever it came from: it is not a problem of the setup or the game.
> Keeping a second copy (US or European) at hand is recommended.

System requirements (Windows): Windows 10 / 11, 64-bit; graphics with **OpenGL 3.3**, or else a
**DirectX 10.1-class GPU** (Intel HD 2000 / 3000 and newer, Radeon HD 3000+, GeForce GT 200+): Options > Video >
Renderer, Auto picks DirectX (ANGLE) by itself where OpenGL 3.3 is missing ([docs/renderer_backends.md](../renderer_backends.md)).

Linux / Steam Deck: the `linux-x86_64.tar.gz` works the same way (`./hotd-setup.sh`). macOS: the `macos-universal.zip`
(unsigned). Step by step for both: [Linux, Steam Deck and macOS](#linux-steam-deck-and-macos) just below. Online play step by step:
[ONLINE HOWTO](../online_howto.md) (also `ONLINE HOWTO.txt` in the package). Mods: the [Modding Guide](../modding.md) (a tutorial for every kind of mod).

Details below: the menu, Boss Mode, PC Mode, the Gallery, the Jukebox, secrets, controllers and light guns, online co-op, mods, Sonic Mode, 4 players, game speed, the CRT filter.

## What you need to play

You must supply your own, legally obtained copies:

- the arcade ROM set: **Revision A only**, MAME's `hotd` set (the original release, prototypes and other revisions are not supported), as a zip or loose files;
- the installed 1998 PC game: its folder, or a `.zip` of that folder (no need to unpack it; the game may sit one
  folder down inside the zip). RAR / 7z archives are not read: convert them to a `.zip` (or unpack them).

The game checks both against the official releases and reads them without changing them. Nothing of the game is
distributed here.

**System requirements** (also above): Windows 10 / 11 64-bit (or Linux / SteamOS / macOS 11+), OpenGL 3.3 (or DirectX
10.1 through ANGLE on Windows), integrated graphics included, 4 GB RAM, a 2-core CPU. Slow PCs: set
Options > Video > Live Background to Off. Trouble with the picture (black, flickering, very slow) or a crash at the
start or on a resolution change: start the game with **`Play (Safe Mode).bat`** (or `hotd.exe --safe-mode`): a 1280 x
720 window, no live attract behind the menu, the menus at 60 fps, no CRT filter, no texture packs. A setting you then
change in Options keeps these values; `HOTDReWritheSetup.bat` starts normally again.

## Linux, Steam Deck and macOS

You need the same two things as on Windows: your own arcade ROM zip (MAME's `hotd` set, Revision A) and your own
1998 PC game (its folder, a `.zip` of it or a CD image). No game data comes with the download.

**Linux Mint, Ubuntu and other desktop Linux** (64-bit x86 with glibc 2.31 or newer and OpenGL 3.3: Linux Mint 20 /
21 / 22, Ubuntu 20.04 / 22.04 / 24.04 and newer, Debian 11+, current Fedora, Arch ...):

1. Download `hotd-rewrithe-v<version>-linux-x86_64.tar.gz` from the GitHub Releases page.
2. Unpack it: right-click it in the file manager -> **Extract Here**, or in a terminal
   `tar -xzf hotd-rewrithe-v*-linux-x86_64.tar.gz`. You get a folder `HOTD ReWrithe Linux`.
3. Open the folder and start **`hotd-setup.sh`**: Linux Mint (Nemo) asks what to do, choose **Run**; Ubuntu (Files)
   needs a right-click -> **Run as a Program**. Or in a terminal: `cd "HOTD ReWrithe Linux" && ./hotd-setup.sh`.
4. The setup window is the same as on Windows: drop or pick your ROM zip and your PC game, then **Install** (a copy in
   `~/Games/HOTD ReWrithe` or a folder you choose, with a desktop icon and an applications menu entry under Games) or
   **Play from here**. Uninstall: `bin/hotd --uninstall` in the installed folder (your settings are kept).
5. Portable instead: put the files in `data/arcade`, `data/pc` and `data/music` of the folder and start `hotd.sh`.

Nothing else needs installing (the game brings its own SDL; sound through PipeWire / PulseAudio / ALSA). On GNOME the
desktop icon may first need a right-click -> **Allow Launching**. A `.7z` / `.rar` of the PC game needs `bsdtar`
(`sudo apt install libarchive-tools`) or 7-Zip; a zip, a folder or a CD image need nothing. Linux does not update
itself: the game tells you when a new version is out and opens the download page.

**Light guns and several mice on Linux** (GitHub #67): the desktop (Wayland always, X11 too) gives the game one cursor
for every mouse, so the game reads the mice and light guns straight from `/dev/input/event*` (the kernel's evdev, no
extra software). That needs read access, once: add yourself to the `input` group,

    sudo usermod -aG input $USER

then log out and back in (or restart). Two mice then work as on Windows: Player 1 Input **Mouse**, Player 2 Input
**Mouse 2**; the desktop cursor aims until a second mouse is used, then each mouse has its own crosshair (the first
used is player 1). Light guns: set the player's input to **Light Gun** (Options -> Controls); which gun / mouse is
whose: Options -> Controls -> **Light Guns** (Assign): click a seat, then click that mouse / pull that gun's trigger.
Without the access the Light Guns page shows **Mice Not Readable** and `hotd.log` says so. A plain single mouse
needs none of this. The `input` group can read every keyboard and mouse on the PC
(as Steam's controller support does); `sudo gpasswd -d $USER input` undoes it.

**Steam Deck (SteamOS)**:

1. Switch to Desktop Mode (Steam button -> Power -> Switch to Desktop).
2. Download the Linux `.tar.gz` (as above) and extract it, e.g. into `~/Games`. Run `hotd-setup.sh` (Dolphin: click
   it, choose **Execute**) and Install, or put your files in the folder's `data/arcade`, `data/pc`, `data/music` (Game
   Mode has no file picker: the game finds them there by itself).
3. Add it to Steam: tick **Add to Steam** in the setup (Steam must be closed for that: right-click Steam in the task
   bar -> Exit first), or by hand: Steam -> Games -> **Add a Non-Steam Game to My Library** -> Browse -> set "File
   type" to **All files** -> pick `hotd.sh` (or `bin/hotd` of the installed copy) -> **Add Selected Programs**.
4. Back to Game Mode (the desktop's "Return to Gaming Mode" icon): the game is under Library -> **Non-Steam**. It runs
   fullscreen at 1280 x 800.

Controls on the Deck: Steam gives the game an Xbox-style pad: a stick aims, **R2** shoots, **L2** reloads, **Start**
(the menu button) pauses / joins, **A** / **B** confirm / go back in the menus and the setup. The touch screen is a
light gun (tap = a shot where you touch; turn on Options -> Auto Reload, a touch cannot shoot off the screen). The
trackpads move the mouse cursor. Gyro aim: pick a Steam Input layout that hands the gyro to the game as a motion
sensor ("Gamepad with Gyro"), then a gyro aim style on the pad's page in Options -> Controls (not tried on a Deck yet).

**macOS** (11 Big Sur or newer, Apple Silicon and Intel):

1. Download `hotd-rewrithe-v<version>-macos-universal.zip` and unzip it (double-click). Move the `HOTD ReWrithe macOS`
   folder where you want it; keep it together.
2. The download is not signed by Apple, so clear its download flag once: open Terminal, type
   `xattr -dr com.apple.quarantine ` (with the space at the end), drag the `HOTD ReWrithe macOS` folder into the
   window, press Return.
3. Right-click (Control-click) **HOTD ReWrithe.app** -> **Open** -> **Open**. On macOS 15 Sequoia and newer:
   double-click it, then System Settings -> Privacy & Security -> **Open Anyway**. After that a double-click starts it.
4. Your files go in `data/arcade`, `data/pc`, `data/music`, or double-click `hotd-setup.command` to check and copy them
   in. (`HOW TO OPEN.txt` in the folder repeats these steps.)

macOS is the least tested system: please report what works and what does not (Issues, with `settings/hotd.log`).

## First launch

The program is not code-signed, so Windows SmartScreen may show "Windows protected your PC / unknown publisher":
click **More info**, then **Run anyway**. To check a download, compare its hash with the SHA-256 values published in the
release notes (the hashes of the package files are printed by `tools\package_hashes.ps1`): `Get-FileHash .\hotd-rewrithe-v1.5.0-win64.zip -Algorithm SHA256` (PowerShell).

## Updates

At start-up the game asks GitHub once whether a newer release of this project is out (Windows; one request to
api.github.com, nothing else is sent). If there is one, a page shows the new version and its changelog with **Update** /
**Not now**. Update downloads the release's Windows zip (with a progress bar), checks it against the release's
`SHA256SUMS.txt` (a mismatch is refused and deleted), then the game closes, the new version is unpacked over the
game's folder (your `settings\` and the game files in `data\` are kept; nothing outside the folder is touched) and the
game starts again, showing What's New. Nothing is downloaded unless you press Update. Off: Options > System > Check
for Updates. Changes per version: [CHANGELOG.md](../../CHANGELOG.md) (`CHANGELOG.txt` in the package).

## Icon and desktop shortcut

No game icon is included. The program reads the icon from your own `THOTD.EXE` (the PC game folder) for its window, and the
Options -> System -> **Desktop Shortcut** (or `hotd.exe --create-shortcut`) puts a shortcut on your desktop and in the Start
menu that shows that icon (it points at your `THOTD.EXE`; nothing is copied, no program file is modified; with a zipped PC
game the window icon still comes from it, the shortcut shows the program's own icon). An existing
shortcut is only replaced after you confirm. The exe files carry a neutral icon of their own; building from source on a
machine where CMake finds your `THOTD.EXE` embeds your icon in your own build (`-DHOTD_LOCAL_ICON=<path>` to point at it,
`-DHOTD_LOCAL_ICON=OFF` to turn it off).

## Play on Steam

Close Steam, then press **Add to Steam** (the main menu's Options -> System,
or `hotd.exe --add-to-steam`). The game adds itself to every Steam account on this PC as a non-Steam game, with library
artwork made at that moment from your own PC game files (nothing is downloaded or shipped). Start Steam: it is in your
Library, and Steam starts `hotd.exe` directly (overlay and play time work; a portable copy finds its `data\` by itself).
Pressing it again updates the entry instead of adding a second one; **[ REMOVE FROM STEAM ]** (or `--remove-from-steam`)
takes it out again. Only Steam's own shortcut list and artwork folder are changed, after a backup
(`shortcuts.vdf.hotd-backup-<time>` next to it); no program file is touched.

## If something goes wrong

- The setup window shows **CANNOT START**: the line starting with `->` says what to choose or where to put it (the arcade
  zip and the PC game swapped, a .7z / .rar or CD image, a zip inside a zip, nothing chosen yet).
- A message about **OpenGL 3.3**: update the graphics driver (from NVIDIA, AMD or Intel). Older graphics: Options >
  Video > Renderer: DirectX (ANGLE) (Auto tries it by itself); it needs DirectX 10.1.
- A black, flickering or very slow picture, or a crash at the start or when the resolution changes: start the game
  with `Play (Safe Mode).bat` and report it with `hotd.log` (it names the graphics card and driver). `HOTD_GL_DEBUG=1`
  (an environment variable) also writes the driver's OpenGL warnings into `hotd.log`.
- The game closed with a message: `crash-<date>.txt` and `hotd.log` are in the settings folder (the package's
  `settings\`, or `%APPDATA%\hotd-rewrite\hotd\` for a build from source); attach both to a bug report.
- Odd settings: delete `launcher.ini` in the settings folder (a damaged one is set aside as `launcher.ini.damaged` by itself).
