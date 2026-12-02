#!/usr/bin/env bash
set -euo pipefail
CORE_DIR="${1:?Core directory required}"
BIOS_DIR="${2:?BIOS directory required}"
mkdir -p "$CORE_DIR" "$BIOS_DIR"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
command -v curl >/dev/null || { echo "Не найден curl."; exit 1; }
command -v unzip >/dev/null || { echo "Не найден unzip."; exit 1; }
echo "Скачиваю Linux core Mednafen PSX"
curl -fL --retry 3 "https://buildbot.libretro.com/nightly/linux/x86_64/latest/mednafen_psx_libretro.so.zip" -o "$TMP/core.zip"
unzip -q "$TMP/core.zip" -d "$TMP/core"
CORE="$(find "$TMP/core" -type f -name 'mednafen_psx_libretro.so' -print -quit)"
[ -n "$CORE" ] && [ -s "$CORE" ] || { echo "В архиве не найден mednafen_psx_libretro.so."; exit 1; }
install -m 0644 "$CORE" "$CORE_DIR/mednafen_psx_libretro.so"
echo "Скачиваю BIOS SCPH1001.BIN"
curl -fL --retry 3 "https://ps1emulator.com/SCPH1001.BIN" -o "$BIOS_DIR/SCPH1001.BIN"
SIZE="$(wc -c < "$BIOS_DIR/SCPH1001.BIN")"
if [ "$SIZE" -lt 131072 ] || [ "$SIZE" -gt 4194304 ]; then
  rm -f "$BIOS_DIR/SCPH1001.BIN"
  echo "BIOS не прошёл проверку размера (получен не BIOS-файл)."
  exit 1
fi
echo "PS1 core and BIOS setup completed."
