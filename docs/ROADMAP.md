# Roadmap

## Milestone A — application shell
- [x] Qt 6 / C++20 application skeleton
- [x] PS3-inspired dark-blue navigation shell
- [x] Game-image folder scanner
- [x] Windows/Linux CI workflow
- [x] Full-screen kiosk launch option

## Milestone B — bootable appliance
- [x] Debian Live configuration
- [x] Openbox + LightDM auto-login configuration
- [x] Launch frontend full-screen on boot
- [x] GitHub Actions ISO build workflow
- [ ] Successful CI ISO build and hardware boot test
- [ ] Persistence test on USB

## Milestone C — real emulation
- [ ] Select and integrate a real DuckStation-derived PS1 engine
- [ ] Embed video output into the Qt-owned viewport (no separate emulator window)
- [ ] Audio callback and synchronization
- [ ] Controller input and hotplug
- [ ] User-provided PS1 BIOS manager
- [ ] Memory cards and save states
- [ ] PS2 emulation engine research and implementation
- [ ] PS2 BIOS manager only after a genuine PS2 engine exists

A UI page or file scanner is not evidence of game compatibility. Only mark a console playable after real-game tests on supported hardware.
