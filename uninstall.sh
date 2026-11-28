#!/usr/bin/env bash
# Removes the installed linux_calendar files for the current user.
set -euo pipefail

pkill -x linux_calendar 2>/dev/null || true

BIN="${XDG_BIN_HOME:-$HOME/.local/bin}/linux_calendar"
DATA_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/linux_calendar"
DESKTOP="${XDG_DATA_HOME:-$HOME/.local/share}/applications/linux_calendar.desktop"
AUTOSTART="${XDG_CONFIG_HOME:-$HOME/.config}/autostart/linux_calendar.desktop"
SETTINGS="${XDG_CONFIG_HOME:-$HOME/.config}/linux_calendar/settings.ini"

rm -f "$BIN" "$DESKTOP" "$AUTOSTART" "$SETTINGS"
rm -rf "$DATA_DIR"

echo "حذف کامل شد."
