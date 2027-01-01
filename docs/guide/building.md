# Building from source

For people who want to compile ReWrithe or read its code. Back to the [front page](../../README.md).

## Build and run

Windows 10 / 11, 64-bit, Visual Studio 2022 build tools, CMake, a GPU with OpenGL 3.3 (or DirectX 10.1 through ANGLE: its DLLs in `private/downloads/angle` or `-DHOTD_ANGLE_DIR`, docs/renderer_backends.md), Python 3 (tools only).

- Configure with CMake (`-DHOTD_FETCH_SDL3=ON` downloads SDL3; `-DHOTD_FETCH_STB=ON` or `-DHOTD_STB_DIR=<folder>`
  adds OGG music via stb_vorbis), then build the `hotd` target in Release.
- `tools\make_portable_hotd.ps1` builds and packs a self-contained folder (program only) with `HOTDReWritheSetup.bat`.
- In the setup window choose your ROM files and your PC game folder or zip, then Play. Command line:
  `hotd.exe --arcade <zip or folder> --pc <folder or zip>`. Portable copy: the game (also started from `bin\hotd.exe` directly, e.g. by Steam) uses `data\arcade\*.zip` (or
  `data\hotd.zip`) and `data\pc` (the unpacked game there or one folder down, else `data\pc\*.zip`). **Autoplay:** `--autoplay` (or Options -> Gameplay -> Start Straight Into Arcade, `autoplay=1` in launcher.ini) boots into the attract (looping); any key or button starts Arcade at once, no main menu, Character Select or title; Esc in the attract opens the main menu; for a light-gun cabinet launcher (add `--players 2`, `--solo-seat 2`, `--difficulty` ...).

## Repository layout

| Folder | Contents |
|---|---|
| `src/` | the game (`game/`, `port/` the rewritten game logic, `render/`, `assets/`), launcher, viewer, proof harness |
| `tools/` | format crackers, MAME / Ghidra scripts, comparison and proof tools ([tools/README.md](../../tools/README.md)) |
| `docs/` | formats, decompilation notes, proof method, teaser plan and status |
| `ROADMAP.md` | the plan |

`private/` (reference dumps, extracted data, decompiler exports) is local only and is never committed.
