# dotfiles
random scripts and stuff

![](desktop.webp)

## What's there?

### `.agents`

Stuff shared by my AI coding agents. `hooks/block-git-skip-hooks` stops them from running `git push`, `commit`, `merge` or `pull` with `--no-verify` (or `git commit -n`), or skipping git hooks some other way, like `HUSKY=0` or `-c core.hooksPath=`. That way they can't get around the signed-commit and Conventional Commits checks in `.config/git/hooks`.

It's wired up for:

- Codex: `.codex/hooks.json`. Codex skips new hooks until you trust them with `/hooks`.
- Claude Code: its settings file isn't in this repo, so add this to `~/.claude/settings.json`:
  ```json
  "hooks": {
    "PreToolUse": [
      {
        "matcher": "Bash",
        "hooks": [{ "type": "command", "command": "\"$HOME/.agents/hooks/block-git-skip-hooks\"", "timeout": 10 }]
      }
    ]
  }
  ```

### `.config`

Config files for my Arch Linux setup, which includes kitty, Hyprland, zsh, waybar.

### `popup`

Media and audio popups for Waybar, written in C++ with Qt. The build steps are under [Things to do](#things-to-do).

### `vps`

Scripts and crons used on my VPS. A `README.md` is included in the folder for more information.

## Arch Setup

### Hyprland Keybinds

- `Win+T`: open kitty
- `Win+Q`: kill active app
- `Win+M`: quit Hyprland (stops the uwsm session)
- `Win+E`: launch Dolphin file manager
- `Win+B`: toggle floating
- `Win+V`: clipboard history
- `Win+R`: exec something with rofi
- `Win+J`: toggle split
- `Win+L`: lock session
- `Win+N`: open notifications panel
- `Win+Shift+S`: take a screenshot
- `Win+.`: copy emoji
- `Alt+Tab`: switch windows (hold Alt, Tab to cycle, release to pick)

Others keybinds are those by default.

### Tools

- Terminal: [kitty](https://sw.kovidgoyal.net/kitty/)
- File Manager: [Dolphin](https://apps.kde.org/dolphin/)
- Wallpaper: [hyprpaper](https://wiki.hypr.land/Hypr-Ecosystem/hyprpaper/). For the wallpaper itself see [wallpaper.png](wallpaper.png).
- Web Browser: Firefox Nightly
- Display Manager: [SDDM](https://github.com/sddm/sddm) (theme: Breeze)
- Screenshots: [hyprshot](https://github.com/Gustash/Hyprshot)
- API Client: [Insomnia](https://insomnia.rest/)
- Volume/brightness OSD: [swayosd](https://github.com/ErikReider/SwayOSD)

## Notes :)

### Packages to install

- SDDM Breeze theme: `plasma-desktop`
- Themes: `nwg-look` for GTK3, `qt6ct` for Qt6
- Keyring: `kwallet5`
- Zsh plugins: `zsh-autosuggestions`, `zsh-syntax-highlighting`
- Screenshots: `hyprshot`
- Fonts: `apple-fonts`, `ttf-apple-emoji`, `ttf-hack-nerd`
- Waybar icons: `otf-font-awesome`
- Waybar media cover: `playerctl`, `jq`, `imagemagick`
- Waybar popups (build): `qt6-base`, `layer-shell-qt`, `libpulse`, `cmake`, `ninja`
- Agent git push hook: `jq`
- Session manager: `uwsm`

### Things to do

- Pick **Hyprland (uwsm-managed)** in SDDM. Session env vars live in `.config/uwsm/env` and `env-hyprland`, not in `hyprland.lua`
- Start the session daemons as systemd user units: `systemctl --user enable hyprpaper waybar swaync cliphist hyprpolkitagent`
- Build the Waybar popups (again after a Qt update if they stop opening):
  ```shell
  cd popup
  cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX="$HOME/.local"
  cmake --build build && cmake --install build
  ```
- VSCode keyring: https://code.visualstudio.com/docs/configure/settings-sync#_recommended-configure-the-keyring-to-use-with-vs-code
- Fix apps list on Dolphin: `sudo ln -s /etc/xdg/menus/plasma-applications.menu /etc/xdg/menus/applications.menu`
- Fix Dolphin emulator not having access to the Bluetooth adapter when passthough'ing it:
  ```shell
  sudo echo 'SUBSYSTEM=="usb", ATTRS{idVendor}=="0a12", ATTRS{idProduct}=="0001", TAG+="uaccess"' > /etc/udev/rules.d/52-dolphin.rules
  sudo udevadm control --reload-rules
  sudo udevadm trigger
  ```
- VMware Workstation closing when the mouse focuses the VM: fixed in libX11 1.8.13 ([MR 293](https://gitlab.freedesktop.org/xorg/lib/libx11/-/merge_requests/293), [libxkbcommon#888](https://github.com/xkbcommon/libxkbcommon/issues/888#issuecomment-3478004721)), so the `libx11-mr293` AUR package isn't needed anymore