#!/usr/bin/env bash
# linux_calendar — build and install for the current user, no root needed:
#   binary  → ~/.local/bin/linux_calendar
#   data    → ~/.local/share/linux_calendar (font + icon)
#   menu    → ~/.local/share/applications/linux_calendar.desktop
# The autostart entry (~/.config/autostart/linux_calendar.desktop) is managed
# by the app itself through the tray menu.
set -euo pipefail
cd "$(dirname "$0")"

echo "کامپایل…"
if [ -x "./linux_calendar" ]; then
    # A prebuilt binary shipped in the release package; no compile needed.
    BIN="./linux_calendar"
else
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release >/dev/null
    cmake --build build -j"$(nproc)"
    BIN="build/linux_calendar"
fi

BIN_DIR="$HOME/.local/bin"
DATA_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/linux_calendar"
DESKTOP_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/applications"

echo "نصب…"
mkdir -p "$BIN_DIR" "$DATA_DIR" "$DESKTOP_DIR"
install -m 755 "$BIN" "$BIN_DIR/linux_calendar"
install -m 644 resources/linux_calendar.png "$DATA_DIR/linux_calendar.png"
install -m 644 resources/vazirmatn-ui-regular.ttf "$DATA_DIR/vazirmatn-ui-regular.ttf"

cat > "$DESKTOP_DIR/linux_calendar.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=linux_calendar
Comment=تاریخ خورشیدی، قمری، میلادی به همراه مناسبت‌ها و تعطیلات، بر اساس منطقهٔ زمانی رسمی تهران
Exec=$BIN_DIR/linux_calendar
Icon=$DATA_DIR/linux_calendar.png
Terminal=false
Categories=Utility;
StartupNotify=false
EOF

command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "$DESKTOP_DIR" || true

echo "نصب کامل شد. برنامه را از منوی برنامه‌ها اجرا کنید یا:"
echo "  $BIN_DIR/linux_calendar"
