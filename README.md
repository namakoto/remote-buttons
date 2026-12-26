# Remote buttons

Press a button on a USB remote or air mouse and choose what it does: any key, a window action
(full screen, maximize, close, next) or a command. Nothing keeps running after you close the window.

By [namakoto](https://github.com/namakoto). MIT licence: free to use and change; keep the copyright notice.

## How it works

- A key: a udev hwdb entry (`/etc/udev/hwdb.d/90-remote-buttons.hwdb`) turns the button's scancode
  into that key. A small root helper writes it through polkit.
- A window action or command (labwc only): the button sends a spare key (F13-F18) and a keybind in
  `~/.config/labwc/rc.xml` acts on it. The previous file is kept as `rc.xml.before-remote`.

## Requirements

Linux with systemd (udev hwdb), polkit with a running agent, Qt 6, a USB receiver (Bluetooth remotes
are not detected). Window actions and commands need labwc and an `rc.xml` with a
`<keyboard>...</keyboard>` section. Adding `<keyboard>` to a file without one should include
`<default />`, or the default shortcuts are lost.

## Install

    sudo apt install --no-install-recommends g++ pkg-config qt6-base-dev   # Debian, Ubuntu
    ./build.sh
    sudo ./install.sh --add-input-group "$USER"     # then log out and in

Remove with `sudo ./uninstall.sh`.

## Instructions for AI agents

1. Check first and report to the user: distribution, `pidof labwc`, `id` (is the user in `input`?),
   whether `/usr` is writable (not on image-based systems such as SteamOS; this installer does not
   support them).
2. Ask before installing packages and before using `--add-input-group`: that group lets every program
   of that user read all keyboard input. Skip the flag if the user already has the group.
3. Run `./build.sh` as the user and `sudo ./install.sh` for the install. Do not add a polkit rule that
   skips the password unless the user asks for it.
4. Verify: `test -x /usr/local/bin/remote-buttons` and that "Remote buttons" shows under Settings.
   Pressing Detect and a remote button needs the user.
5. Never edit the hwdb file or `rc.xml` by hand while the app is open.

## Status

The author runs it on Ubuntu 26.04 (arm64) with LXQt on labwc and one USB air mouse; key remapping
was used with a real button. Window actions and commands passed a save-and-reload test but have not
been tried with a real button yet. Other distributions and desktops are untested.
