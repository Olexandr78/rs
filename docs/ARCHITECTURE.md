# Architecture

## Application layers

- **Qt frontend:** XMB-inspired navigation, library view and embedded game viewport.
- **Library:** filesystem discovery and metadata persistence.
- **Emulator contract:** `IEmulatorCore` keeps UI code independent from any emulator SDK.
- **Video/audio/input services:** host-owned services that a future backend can feed.
- **BIOS manager:** user-selected BIOS paths and validation; BIOS files are never distributed.

## Emulator reality

DuckStation is a PlayStation 1 emulator. It is not a PS1+PS2 engine and its upstream project does not expose a PS2 mode. A PS2 page in the UI is informational only until a genuine PS2 implementation is integrated.

Do not create a fake DuckStation PS2 adapter. Do not route PS2 games to another emulator without explicit product approval.

## Embedded rendering requirement

The eventual core must render into a RetroStation-owned viewport. It must not create or show a separate emulator window. The backend contract will be extended with a frame/audio callback contract and explicit lifecycle/thread ownership before the first core is connected.

## Threading

- Qt widgets are only touched on the GUI thread.
- Emulation runs on a dedicated worker thread.
- Audio uses a bounded queue and a dedicated output callback.
- Video frames cross the thread boundary through owned buffers or a documented zero-copy lifetime contract.
- Shutdown joins workers before destroying renderer or audio resources.

## Data ownership

Game images and BIOS files remain user-owned. RetroStation stores only paths and metadata in its application data directory unless the user explicitly configures another location.
