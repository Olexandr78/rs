# Optical discs, saved games and PS1 memory cards

## Working in the current frontend

- The Media menu enumerates physical optical-drive devices on Windows and Linux, including empty drives.
- Importing a CUE sheet copies the CUE and every referenced track into the application's Saved Games folder. Selecting a BIN with a matching CUE imports both. Existing files are never overwritten; partial copies are rolled back on an import error.
- Other supported single-file formats are copied into Saved Games. The source file is left untouched.
- Saved Games are scanned separately and also added to the general game library.
- The Memory Cards menu can create a blank 128 KiB .mc image, validate and import an existing card, export a card, or open the card folder.
- Card images are stored under the application's writable data directory.

## Format and limitations

A PS1 raw memory card image is 128 KiB (131072 bytes). The manager checks the MC header and exact image size. This makes it a correctly sized raw card file, but does not itself emulate the card's PS1 serial protocol or perform game save operations.

Drive enumeration is not CD-ROM emulation. The application currently has no embedded PS1 emulator core, so it cannot yet boot a physical disc, render a game, mount a memory card into a running game, or copy a disc into a playable image. Those features require integrating and testing a real PS1 core with a host video/audio/input interface and a disc source implementation. DuckStation is PS1-only; it is not a PS2 emulator.
