# RetroStation OS — bootable USB

RetroStation OS is a Debian Live based, x86-64 bootable environment. It starts a lightweight Openbox session and launches the RetroStation Qt frontend full-screen.

## What this image does

- Boots from a USB drive or optical image on compatible x86-64 PCs.
- Starts directly in the RetroStation shell after automatic live-user login.
- Creates user directories for PS1/PS2 game images, BIOS files, saves and states.
- Uses the same application frontend as the desktop build.

## Current limitations — read before use

- This is a **live session**, not an installer. It does not repartition or install over Windows.
- The ISO is not built or tested until the GitHub Actions workflow completes successfully.
- Persistence is not automatically configured by this build. Without a Debian Live persistence partition, files written during a live session may be lost after reboot.
- The current frontend is an early library shell. It does not yet boot games because a real embedded emulator backend is not integrated.
- DuckStation emulates PS1, not PS2. PS2 game execution is unavailable until a genuine PS2-capable engine is implemented.
- No BIOS, commercial game image, firmware dump or proprietary PlayStation asset is included.

## Build the ISO

Run **Actions → Build RetroStation OS ISO → Run workflow** in GitHub, or push a tag matching `os-v*`.

The workflow builds the Qt application, stages it in the Debian Live filesystem and produces `RetroStation-OS-amd64.iso` as a downloadable workflow artifact.

## Write to USB with Rufus

1. Download the ISO artifact from the completed GitHub Actions run.
2. Open Rufus and select the USB drive (all data on that drive can be erased).
3. Select the RetroStation OS ISO.
4. Use the recommended ISO image mode if Rufus asks.
5. Start writing and wait for completion.
6. Boot the target PC from the USB using its one-time boot menu.
7. Try UEFI boot first. Secure Boot may need to be disabled if the firmware rejects the image.

The ISO is an amd64 hybrid image. It is not intended for ARM PCs.

## Persistence

A normal live USB session is temporary. To retain game files, BIOS paths and settings between boots, configure a Debian Live persistence partition on the USB and label it `persistence`, with a root-level `persistence.conf` containing:

```
/ union
```

Persistence setup is an advanced operation and repartitioning the USB can erase its contents. Back up the USB first.

## Data directories

The live user receives:

- `~/RetroStation/games/ps1`
- `~/RetroStation/games/ps2`
- `~/RetroStation/bios/ps1`
- `~/RetroStation/bios/ps2`
- `~/RetroStation/saves`
- `~/RetroStation/states`
- `~/RetroStation/screenshots`

Only add BIOS files and game images that you are legally entitled to use.
