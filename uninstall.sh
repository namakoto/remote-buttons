#!/bin/sh
# Remove the app and the button assignments it wrote. Reconnect the remote afterwards.
# Window actions in ~/.config/labwc/rc.xml: delete the block between the "remote-buttons" comments.
set -eu
[ "$(id -u)" = 0 ] || { echo "run with sudo" >&2; exit 1; }
rm -f /usr/local/bin/remote-buttons /usr/local/libexec/remote-buttons-apply \
  /usr/share/polkit-1/actions/io.github.namakoto.remote-buttons.policy \
  /usr/share/applications/remote-buttons.desktop /usr/share/icons/hicolor/scalable/apps/remote-buttons.svg \
  /etc/udev/hwdb.d/90-remote-buttons.hwdb
systemd-hwdb update
echo "Removed."
