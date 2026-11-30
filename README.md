# RetroStation

A cross-platform C++20 PlayStation frontend with a PlayStation 3 XMB-inspired interface.

## Current milestone

The first source milestone establishes:
- a Qt 6 desktop application;
- an XMB-style navigation shell;
- a local PlayStation game-library scanner;
- a clean emulator-backend boundary;
- CMake-based Windows and Linux builds.

## Emulator support: important technical boundary

The upstream **DuckStation project is a PlayStation 1 emulator**. It does not currently provide PlayStation 2 emulation. RetroStation will not label PS2 games as playable through DuckStation or silently launch a different emulator.

The application architecture keeps the emulator backend replaceable. PS1 integration with a legally obtained DuckStation-compatible core is a separate milestone. PS2 support remains explicitly unavailable until a real, tested PS2-capable implementation exists.

BIOS files and game images are not bundled. Users must provide files they are legally entitled to use.

## Requirements

- CMake 3.24+
- C++20 compiler
- Qt 6.4+ (Core, Gui, Widgets)

## Build

### Windows (PowerShell)

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.x.x/msvc2022_64"
cmake --build build --config Release
```

### Linux

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

Run the resulting `RetroStation` executable from the build directory.

## Initial supported library extensions

PS1-oriented discovery: `.cue`, `.bin`, `.chd`, `.iso`, `.img`, `.pbp`, `.m3u`.

The scanner only indexes files; it does not claim that every format is accepted by every future core.

## Project status

Early development. The initial release is not yet an emulator and does not execute game images.
