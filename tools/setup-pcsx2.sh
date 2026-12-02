#!/usr/bin/env bash
set -euo pipefail
INSTALL_DIR="${1:?Install directory required}"
mkdir -p "$INSTALL_DIR"
command -v curl >/dev/null || { echo "Для АвтоНастройки нужен curl."; exit 1; }
command -v python3 >/dev/null || { echo "Для АвтоНастройки нужен python3."; exit 1; }
API="$(curl -fsSL -H 'User-Agent: RetroStation-AutoSetup' https://api.github.com/repos/PCSX2/pcsx2/releases/latest)"
URL="$(python3 -c 'import json,sys; d=json.load(sys.stdin); a=[x for x in d.get("assets",[]) if "linux-appimage-x64-Qt.AppImage" in x["name"]]; print(a[0]["browser_download_url"] if a else "")' <<< "$API")"
[ -n "$URL" ] || { echo "В официальном релизе PCSX2 не найден Linux x64 AppImage."; exit 1; }
mkdir -p "$INSTALL_DIR/inis" "$INSTALL_DIR/bios"
echo "Скачиваю официальный PCSX2 AppImage"
curl -fL "$URL" -o "$INSTALL_DIR/pcsx2.AppImage"
chmod +x "$INSTALL_DIR/pcsx2.AppImage"
touch "$INSTALL_DIR/portable.txt"
echo "PCSX2 установлен в $INSTALL_DIR"
