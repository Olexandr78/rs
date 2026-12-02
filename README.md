# RetroStation

RetroStation is a Qt 6 desktop frontend for PlayStation 1 Libretro cores.

## Current implementation

- Loads an external Libretro core dynamically (`.dll`, `.so`, or `.dylib`).
- Opens PS1 game images supported by the selected core: CUE, BIN, ISO, CHD, PBP, CCD, TOC and M3U are offered in the file picker.
- Runs the core in the application window and forwards video frames to the Qt display.
- Sends stereo 16-bit audio to the system audio output.
- A dockable game library scans a chosen folder recursively, avoids listing BIN tracks separately when a same-name CUE exists, and launches titles on double-click.
- Imports CUE/M3U disc sets with referenced track files into the library.
- Detects optical drives (Windows and Linux) and passes the device path to the selected core; actual physical-disc support depends on that core.
- Native gamepad input: XInput and DirectInput on Windows; Linux joystick devices (`/dev/input/js0`); digital buttons and both analog sticks are forwarded to the PS1 core, alongside keyboard controls.
- Uses Libretro's disk-control callbacks for eject/insert and multi-disc next/previous actions when the selected core exposes them.
- Saves and restores core save states (`.state`) through the Libretro serialization API, with atomic writes and file-size validation.
- Pause/resume, fullscreen and PNG screenshots.
- Core API version is checked before initialization; legacy core options are initialized from their declared defaults.
- Keyboard mapping:
  - D-pad: arrow keys
  - Cross: Z
  - Circle: X
  - Square: A
  - Triangle: S
  - Start: Enter
  - Select: Backspace
  - L1 / R1: Q / W
  - P: pause/resume
  - F11: toggle fullscreen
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

The project builds the open-source Beetle PSX Libretro core separately for Windows/Linux. The Debian Live ISO build compiles and installs the core into the image. Desktop users download the matching `beetle-psx-windows` or `beetle-psx-linux` artifact from the **Build bundled PS1 core** workflow, extract the core library (and, on Windows, the included MinGW runtime DLLs) into a `cores` subfolder beside the application, and launch RetroStation. The application checks that folder automatically. Beetle PSX uses OpenBIOS when no firmware is supplied, while user-provided BIOS files can be placed in the configured system folder.

The core's own compatibility and format support determine which games can run. Use game images and BIOS files that you are legally entitled to use.

## Current limitations

- This is a desktop frontend, not a self-contained PlayStation emulator: a compatible Libretro core must be supplied by the user.
- Physical optical-disc reading/ejection is not implemented yet; use a disc image.
- Per-game profiles and controller remapping UI are not implemented yet.
- Physical-disc ripping uses the external `cdrdao` utility (included in the Live ISO); on Windows, cdrdao and a working ASPI device ID must be available.
- Physical-disc loading is attempted through the selected core's raw-device support. Beetle PSX supports physical CD-ROM playback; the operating system must grant access to the optical drive. Copying/ripping a physical disc into an image file is not implemented yet.
- The bootable ISO workflow builds the Debian Live system and Beetle PSX core; the BIOS can use Beetle's OpenBIOS fallback or a user-supplied image.
- The memory-card bridge uses the selected card file as the core's per-game `.srm` save file. Compatibility depends on the core's memory-card implementation.
- Only the video pixel formats XRGB8888 and RGB565 are accepted.

These limitations are explicit; the application does not present unavailable functions as working features.


## Build artifacts

GitHub Actions publishes `RetroStation-windows-latest` and `RetroStation-ubuntu-24.04` desktop artifacts, plus the matching Beetle PSX core artifacts. The `Build bootable RetroStation ISO` workflow publishes `RetroStation-Live-ISO` when the image build completes. Workflow artifacts are temporary downloads and expire according to the retention shown by GitHub Actions.

## Bootable USB persistence

The Live ISO boots without installing an operating system. To keep memory cards, save states and copied games after shutdown, create a writable USB persistence partition labelled `persistence` and place a file named `persistence.conf` at its root containing:

```
/ union
```

Without a persistence partition, the live session is temporary and files stored in the live user's home directory are lost at shutdown. You can also choose a writable mounted drive as the game-library folder.
