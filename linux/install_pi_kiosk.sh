#!/usr/bin/env bash
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
ARCH="$(uname -m)"
BIN="$DIR/EuroTRK-Pi-armhf-v2.4.7"
[ "$ARCH" = "aarch64" ] && BIN="$DIR/EuroTRK-Pi-arm64-v2.4.7"
[ -f "$BIN" ] || { echo "Missing $BIN"; exit 1; }

sudo apt-get update
sudo apt-get install -y --no-install-recommends xserver-xorg xinit x11-xserver-utils libx11-6 libxft2 libasound2 fonts-dejavu-core
sudo cp "$BIN" /usr/local/bin/eurotrk && sudo chmod +x /usr/local/bin/eurotrk
mkdir -p "$HOME/eurotrk-data"
printf '#!/bin/sh\nxset s off -dpms s noblank 2>/dev/null || true\ncd "$HOME/eurotrk-data"\nexec /usr/local/bin/eurotrk --embedded\n' > "$HOME/.xinitrc"
chmod +x "$HOME/.xinitrc"
grep -q "startx" "$HOME/.bash_profile" 2>/dev/null || printf '\n[ -z "$DISPLAY" ] && [ "$(tty)" = "/dev/tty1" ] && exec startx -- -nocursor\n' >> "$HOME/.bash_profile"
echo "DONE! Set Console Autologin in 'sudo raspi-config' and reboot."
