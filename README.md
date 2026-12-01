# RetroStation

RetroStation is a Qt 6 desktop frontend for PlayStation 1 Libretro cores.

## Current implementation

- Loads an external Libretro core dynamically (`.dll`, `.so`, or `.dylib`).
- Opens PS1 game images supported by the selected core: CUE, BIN, ISO, CHD, PBP, CCD, TOC and M3U are offered in the file picker.
- Runs the core in the application window and forwards video frames to the Qt display.
- Sends stereo 16-bit audio to the system audio output.
- Keyboard mapping:
  - D-pad: arrow keys
  - Cross: Z
  - Circle: X
  - Square: A
  - Triangle: S
  - Start: Enter
  - Select: Backspace
  - L1 / R1: Q / W
  - Escape: eject the running game
- Configures system/BIOS and save directories through Libretro environment callbacks.
- Creates 128 KiB PlayStation memory-card images and can use a selected `.mc`, `.mcr` or `.srm` file as the game's save RAM file.
- Remembers core, BIOS directory and memory-card selections with QSettings.
- GitHub Actions builds the desktop application on Windows and Ubuntu.

## Build

Requirements: CMake 3.21+, a C++20 compiler, Qt 6.4+ with Widgets and Multimedia.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

On Windows, run `build/Release/retrostation.exe`. On Linux, run `build/retrostation`.

## First launch

1. Obtain a compatible PlayStation 1 Libretro core separately. RetroStation does not bundle emulator cores or copyrighted BIOS files.
2. Start RetroStation and choose **File → Select PS1 core**.
3. If you have a PlayStation BIOS, choose its directory under **System → Select BIOS folder**. The selected core determines the accepted BIOS filenames and whether a BIOS is required.
4. Optionally create or select a memory card under **File**.
5. Choose **File → Open game image** and select a disc image supported by the core.

The core's own compatibility and format support determine which games can run. Use game images and BIOS files that you are legally entitled to use.

## Current limitations

- This is a desktop frontend, not a self-contained PlayStation emulator: a compatible Libretro core must be supplied by the user.
- Physical optical-disc reading/ejection is not implemented yet; use a disc image.
- Gamepad input, save-state UI, multi-disc management, per-game profiles and the bootable USB/ISO edition are not implemented yet.
- The memory-card bridge uses the selected card file as the core's per-game `.srm` save file. Compatibility depends on the core's memory-card implementation.
- Only the video pixel formats XRGB8888 and RGB565 are accepted.

These limitations are explicit; the application does not present unavailable functions as working features.
