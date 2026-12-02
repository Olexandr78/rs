# RetroStation

RetroStation is a Qt 6 frontend for PlayStation 1 and PlayStation 2. PS1 uses Libretro/Beetle PSX; PS2 launches the official PCSX2 emulator as a separate process. It includes a game library, memory-card handling, save states, gamepad input and a Debian Live USB build.

## Implemented

- Dynamically loads a Libretro core (.dll, .so, .dylib) and checks its API version.
- Builds the open-source Beetle PSX Libretro core for Windows and Linux. The Live ISO build compiles and installs the core inside the image.
- Opens PS1 images supported by the core: CUE, BIN, ISO, CHD, PBP, CCD, TOC and M3U.
- Displays core video in the Qt window and outputs stereo audio.
- Provides a recursive, dockable game library. Matching BIN tracks are hidden when a CUE or TOC descriptor is present.
- Imports CUE, TOC and M3U disc sets with their referenced files; CCD imports include matching IMG/SUB companion files. Selecting a BIN automatically chooses a matching CUE when present.
- Detects optical drives on Windows and Linux. Physical discs are read into a multi-track BIN/CUE image before being passed to Beetle PSX; raw device paths are never passed as game filenames.
- Provides disc eject/insert and previous/next disc controls through the Libretro disk-control interface when the core exposes it.
- Copies game images into a separate **Saved Games** library. Physical CD reading creates a multi-track image and can launch it immediately.
- Saves and restores emulator states as .state files through Libretro serialization, using atomic file writes.
- Creates 128 KiB .mc memory cards and bridges a selected .mc, .mcr or .srm card to the core's per-game .srm file. Card updates use atomic replacement.
- Supports XInput and DirectInput gamepads on Windows, Linux joystick devices (/dev/input/js0), digital controls and both analog sticks.
- Includes keyboard controls, pause/resume, fullscreen and PNG screenshots.
- Adds a searchable game-library browser and a persistent 12-entry recent-games list for one-click relaunch.
- Adds an in-game performance HUD showing the active title, rendered resolution and measured video callback FPS; toggle it with F3. F5/F8 save and restore a per-game quick slot without opening a file dialog.
- Includes a real non-interactive Qt startup smoke test used by the Live ISO hook and Linux CI.
- Remembers core, BIOS directory, library folder and memory-card selection using QSettings.
- Adds a PS2 launcher backed by PCSX2, with a one-click AutoSetup that downloads the official latest stable release and prepares portable folders.
- Builds Windows/Linux desktop artifacts and a bootable Debian Live ISO through GitHub Actions.

## PlayStation 2 and AutoSetup

Choose **PlayStation 2 → АвтоНастройка** (or the matching XMB item). The setup downloads the latest stable PCSX2 release from the official PCSX2 GitHub project, extracts it into `~/RetroStation/PS2/PCSX2` (Windows: `%USERPROFILE%\\RetroStation\\PS2\\PCSX2`), and creates portable `inis` and `bios` folders. PS2 images belong in `RetroStation/PS2/Games`. Use **PlayStation 2 → Запустить образ PS2** to launch ISO, CHD, CSO, ZSO or ELF files in PCSX2 fullscreen. **Запустить диск PS2 (E:)** passes the physical optical drive to PCSX2 directly (Windows drive E:; Linux `/dev/sr0`). A real PS2 BIOS dump from a console you own is required; AutoSetup deliberately does not download copyrighted BIOS files. Put `.bin` BIOS files in `RetroStation/PS2/PCSX2/bios`. On Windows, the official PCSX2 build requires the x64 Microsoft Visual C++ runtime.

## Keyboard controls

| Action | Key |
|---|---|
| D-pad | Arrow keys |
| Cross / Circle | Z / X |
| Square / Triangle | A / S |
| Start / Select | Enter / Backspace |
| L1 / R1 | Q / W |
| L2 / R2 | 1 / 2 |
| L3 / R3 | 3 / 4 |
| Pause / resume | P |
| Fullscreen | F11 |\n| Performance HUD | F3 |
| Quick save current game | F5 |
| Quick load current game | F8 |
| Eject game | Escape |

## Build desktop app

Requirements: CMake 3.21+, C++20 compiler, Qt 6.4+ with Widgets and Multimedia.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Windows executable: build/Release/retrostation.exe

Linux executable: build/retrostation

## First launch

1. Download the matching beetle-psx-windows or beetle-psx-linux artifact from the **Build bundled PS1 core** workflow.
2. Extract the core library into a cores folder beside the RetroStation executable. On Windows, place the included MinGW runtime DLLs beside retrostation.exe so the Windows loader can find them.
3. Start RetroStation. It automatically checks the cores folder; otherwise use **File → Select PS1 core**.
4. Optionally choose a BIOS directory under **System → Select BIOS folder**. Beetle PSX provides an OpenBIOS fallback if no firmware is supplied; a user BIOS can be used instead.
5. Create or select a memory card under **File**, then open a game image or double-click a library entry.

Use game images and BIOS files that you are legally entitled to use.

## Physical discs and disc copies

RetroStation does not hand a raw drive path to the emulator. On Windows it uses the native CD-ROM table-of-contents and raw-sector IOCTLs to read each data/audio track into separate BIN files and writes a CUE descriptor. On Linux it uses `cdrdao read-cd --read-raw` followed by `toc2cue`. The resulting CUE is launched by the PS1 core.

On Windows, raw reading is handled by the native Windows CD-ROM API; no external CD-reading utility or ASPI installation is required. On Linux, install `cdrdao` (the Live ISO already includes it) and ensure the current user has permission to read the optical device. Reading a disc can take several minutes.

## Bootable USB and persistence

The dedicated **RetroStation ISO Builder** workflow publishes a Debian Live hybrid ISO with RetroStation, the Beetle PSX core and cdrdao. It boots without installing an operating system.

To keep memory cards, save states and copied games after shutdown, create a writable USB persistence partition labelled persistence and place a file named persistence.conf at its root containing:

    / union

Without a persistence partition, the live session is temporary and files in the live user's home directory are lost at shutdown. You can also select a writable mounted drive as the game-library folder.

## Build artifacts

GitHub Actions publishes:
- RetroStation-windows-latest and RetroStation-ubuntu-24.04 desktop artifacts.
- beetle-psx-windows and beetle-psx-linux core artifacts.
- RetroStation-Live-ISO from the bootable ISO workflow.

Workflow artifacts are temporary downloads and expire according to GitHub Actions retention.

## Remaining limitations

- Desktop builds require the matching external Libretro core artifact; the Live ISO includes Beetle PSX.
- Per-game profiles and a controller-remapping UI are not implemented.
- Physical-disc reading depends on the drive and OS permitting raw-sector access. Windows uses native IOCTLs; Linux requires cdrdao/toc2cue and optical-drive permissions.
- Memory-card file compatibility ultimately depends on the selected core's memory-card implementation.
- Only XRGB8888 and RGB565 video pixel formats are accepted.
