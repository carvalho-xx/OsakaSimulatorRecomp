# OsakaSimulatorRecomp

Native Linux (x86_64) and Windows (x64) port of *Osaka Simulator* (`tsu_han.exe`), written in C++20 with SDL2 and OpenGL 3.3 Core.

This repository does not include any original game files. You need your own copy of the original game.

## Quick Start

1. **Download a release**
   Grab the latest Windows `.zip` or Linux `.tar.gz` from the [Releases](../../releases) page and extract it.

2. **Add the original game files**
   `osaka-sim` automatically finds the original `.bin` files (`model/`, `animation/`, `texture/`, `sound/`, `clipper/`) regardless of folder name. Put them in any of these spots:
   - Directly next to `osaka-sim(.exe)` inside `bin/`
   - Inside any subfolder next to `osaka-sim(.exe)` (or next to `bin/` in the extracted release folder)

   ```text
   OsakaSimulatorRecomp/
   ├── bin/
   │   └── osaka-sim(.exe)
   └── <original-game-folder>/
       ├── model/
       ├── animation/
       ├── texture/
       └── ...
   ```

   The original files are never modified. Saves (`tsu_han.dat`) and config (`tsu_han.cfg`) are written outside the original game folder (override with `--save-dir`).

3. **Run**
   - **Windows:** double-click `bin\osaka-sim.exe`
   - **Linux:** run `./bin/osaka-sim`

   If you keep the original game files somewhere else, pass `--data-dir "/path/to/original/game/folder"`.

## Controls

Osaka runs autonomously as a desktop toy — clicking on her does nothing, matching `tsu_han.exe`.

- **Right-click** or **`M`**: open/close the 3D Config Menu (pauses simulation)
- **Left-click on `TSU_HANTV`**: buy the current item during a broadcast
- **Left-drag / scroll wheel**: pan and zoom (when Camera Mode is set to Manual)
- **Drag the round frame**: move the window (when Fix Mode is off)
- **`1` / `2` / `3`**: switch window size presets (640 / 800 / 1200)
- **`F11`**: toggle fullscreen
- **`F3`**: toggle debug overlay and hotkeys (`T` TV shop, `O` outfit, `A` accessory, `N` next routine, `F` face, `Y` +5000 yen, `D` time of day, `E` ending)
- **`Esc`**: close menu, skip ending, or save and quit

## Common CLI Flags

| Flag | Description |
| --- | --- |
| `--data-dir <dir>` | Custom path to the folder containing the original game files (auto-detected by default) |
| `--save-dir <dir>` | Writable folder for `tsu_han.dat` and `tsu_han.cfg` |
| `--lang <en\|jp>` | Config menu language (`en` default, `jp` original Japanese) |
| `--msaa <0\|2\|4>` | MSAA samples with automatic fallback (default `4`) |
| `--screensaver` | Enable the 30s idle screensaver overlay |
| `--help` | List all options |

## Building from Source

Requires CMake, a C++20 compiler, SDL2, and OpenGL headers.

```bash
# Linux (Ubuntu/Debian: sudo apt install build-essential cmake libsdl2-dev libgl-dev)
cmake --preset linux-release
cmake --build --preset linux-release -j
ctest --preset linux-release
```

```powershell
# Windows (Visual Studio 2022 + vcpkg: vcpkg install sdl2:x64-windows)
cmake --preset windows-msvc-release -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build --preset windows-msvc-release
```

Reverse-engineering notes and `tsu_han.exe` address maps are in [docs/ROADMAP.md](docs/ROADMAP.md).
