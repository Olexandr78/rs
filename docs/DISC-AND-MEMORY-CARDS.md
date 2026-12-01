# Optical discs, imported games and PS1 memory cards

## Intended flow
1. Detect mounted optical-media volumes and show their mount paths.
2. A compatible emulator backend must read the physical disc device directly for true play-from-disc. A mounted data volume is not equivalent to a PlayStation CD-ROM image.
3. Import a supported game image into the local Saved Games library. The source is never deleted.
4. Imported games remain available after removable media is ejected.
5. PS1 memory cards use raw 128 KiB images (.mc): 16 sectors of 8 KiB, stored in the application data directory under memory-cards.

## Current implementation boundary
RetroStation does not yet have a connected PS1 emulator core. Disc-volume detection and the .mc file manager are storage infrastructure, not game execution. Direct disc emulation, in-game card mounting, save/load operations and card formatting require integration with a real PS1 core (DuckStation) before they can be enabled.

The card manager creates 131072-byte raw card images with the MC signature and validates existing cards by signature and size. Existing .mc cards can be copied into the memory-cards folder.
