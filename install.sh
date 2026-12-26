#!/bin/sh
# Install Remote buttons and add it to the Settings menu.
#   ./build.sh && sudo ./install.sh [--add-input-group USER]
# The app reads /dev/input/event* to see which button you press. --add-input-group gives USER that
# right. Be aware: it also lets every program run by USER read all keyboard input.
set -eu
cd "$(dirname "$0")"
D=${DESTDIR:-}
add_user=
case "${1:-}" in
  "") ;;
  --add-input-group) add_user=${2:?user name missing} ;;
  *) echo "usage: $0 [--add-input-group USER]" >&2; exit 2 ;;
esac
[ -n "$D" ] || [ "$(id -u)" = 0 ] || { echo "run with sudo" >&2; exit 1; }
[ -x build/remote-buttons ] || { echo "run ./build.sh first" >&2; exit 1; }
install -Dm755 build/remote-buttons "$D/usr/local/bin/remote-buttons"
install -Dm755 src/remote-buttons-apply "$D/usr/local/libexec/remote-buttons-apply"
install -Dm644 data/remote-buttons.policy "$D/usr/share/polkit-1/actions/io.github.namakoto.remote-buttons.policy"
install -Dm644 data/remote-buttons.desktop "$D/usr/share/applications/remote-buttons.desktop"
install -Dm644 data/remote-buttons.svg "$D/usr/share/icons/hicolor/scalable/apps/remote-buttons.svg"
if [ -z "$D" ]; then
  command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -qtf /usr/share/icons/hicolor || true
  command -v update-desktop-database >/dev/null && update-desktop-database -q || true
  [ -z "$add_user" ] || usermod -aG input "$add_user"
fi
echo "Installed. Open 'Remote buttons' from the Settings menu."
[ -z "$add_user" ] || echo "$add_user must log out and in again for the input group to apply."
