#!/usr/bin/env bash
set -euo pipefail
INSTALL_DIR="${1:?Install directory required}"
GAMES_DIR="${2:?Games directory required}"
mkdir -p "$INSTALL_DIR" "$GAMES_DIR"
command -v curl >/dev/null || { echo "Для АвтоНастройки нужен curl."; exit 1; }
command -v python3 >/dev/null || { echo "Для АвтоНастройки нужен python3."; exit 1; }
command -v tar >/dev/null || { echo "Не найден tar."; exit 1; }
API="$(curl -fsSL -H 'User-Agent: RetroStation-AutoSetup' https://api.github.com/repos/PCSX2/pcsx2/releases/latest)"
URL="$(python3 -c 'import json,sys; d=json.load(sys.stdin); a=[x for x in d.get("assets",[]) if x["name"].endswith("linux-appimage-x64-Qt.AppImage")]; print(a[0]["browser_download_url"] if a else "")' <<< "$API")"
[ -n "$URL" ] || { echo "В официальном релизе PCSX2 не найден Linux x64 AppImage."; exit 1; }
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
echo "Скачиваю официальный PCSX2 AppImage"
curl -fL --retry 3 "$URL" -o "$INSTALL_DIR/pcsx2.AppImage"
chmod +x "$INSTALL_DIR/pcsx2.AppImage"
mkdir -p "$INSTALL_DIR/inis" "$INSTALL_DIR/bios" "$INSTALL_DIR/memcards" "$INSTALL_DIR/sstates" "$INSTALL_DIR/snaps" "$GAMES_DIR"
touch "$INSTALL_DIR/portable.txt"
cat > "$INSTALL_DIR/inis/PCSX2.ini" <<EOF
[Folders]
Bios = $INSTALL_DIR/bios
MemoryCards = $INSTALL_DIR/memcards
Savestates = $INSTALL_DIR/sstates
Snapshots = $INSTALL_DIR/snaps
Logs = logs
Cheats = cheats
Patches = patches
Cache = cache
Textures = textures
Videos = videos
EOF
echo "PCSX2 portable установлен; BIOS: $INSTALL_DIR/bios; игры: $GAMES_DIR"
