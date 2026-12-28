# Wallpaper Engine for Linux

An app to use your [Wallpaper Engine](https://store.steampowered.com/app/431960/Wallpaper_Engine) wallpapers on Linux,
without Proton. It shows the ones Steam has downloaded, puts them on your desktop, and finds new ones in the Workshop.

- A different wallpaper on each screen, or the same on all of them. They come back when you log in.
- Scene, video and web wallpapers, with their own options, sound and mouse effects.
- Zoom, move and fit each wallpaper to your screen.
- Search the Workshop, download and remove wallpapers without leaving the app.
- Favorites, with automatic rotation.
- English and Spanish, light and dark.

## Does it work on my system?

It depends on the desktop, not on the distribution: **you need KDE Plasma 6**. It does not work on GNOME, Hyprland,
XFCE or other desktops, because Plasma is what draws the wallpapers.

| System | |
|---|---|
| CachyOS, Plasma 6 on Wayland | Made and used here |
| Arch and others based on it, with Plasma 6 | Ready-made package |
| Fedora with Plasma 6 | Builds from source; not tried on a real desktop |
| Other distributions with Plasma 6 and Qt 6.9 or later | Should build from source; not tried |

You also need Steam with Wallpaper Engine bought and installed, and a graphics card with Vulkan.

## Install

### CachyOS and Arch

1. Download `wallpaper-engine-linux-x86_64.pkg.tar.zst` from the
   [latest release](https://github.com/rene-roid/wallpaper-engine-linux/releases/latest).
2. Install it:

   ```sh
   sudo pacman -U ~/Downloads/wallpaper-engine-linux-x86_64.pkg.tar.zst
   ```

3. Open **Wallpaper Engine (Linux)** from the application menu, pick a screen, pick a wallpaper. That's it.

To update, do the same with the new release, then log out and back in.

### Other distributions

Build it from source. It takes a few minutes and everything goes in your home folder:

```sh
git clone https://github.com/rene-roid/wallpaper-engine-linux
cd wallpaper-engine-linux
sudo ./packaging/fedora-deps.sh   # only on Fedora; elsewhere, install the equivalent packages
./install.sh
```

The panel restarts once at the end. To update: `git pull && ./install.sh`.
Use one way or the other: run `./uninstall.sh` before switching to the package.

## Uninstall

This puts back the wallpapers you had before.

- Package: `wallpaper-engine-linux --restore`, then `sudo pacman -R wallpaper-engine-linux`
- From source: `./uninstall.sh` (`--all` also deletes favorites, settings and backups)

## Good to know

- Downloading and removing wallpapers goes through Steam, so it must be open. It also needs any Linux game that ships
  `libsteam_api.so`. Steam shows Wallpaper Engine as running for a moment.
- The app only reads the Steam folder; it never changes your wallpapers.
- There is no wallpaper editor, and wallpapers of the "application" type do not work.
- Large scenes can take a few seconds to appear the first time.
- If a big Plasma or Qt update leaves the wallpaper black, install the latest release again. From source, delete
  `build/out` and run `./install.sh`.
- Settings are in `~/.config/wallpaper-engine-linux/`.
- Terminal: `wallpaper-engine-linux --list | --screens | --screen NAME --set ID | --restore`.

## Development

The app in `app/` is C++ and Qt 6. The wallpapers are drawn by
[CaptSilver/wallpaper-engine-kde-plugin](https://github.com/CaptSilver/wallpaper-engine-kde-plugin) (GPL-2.0), pinned to
a commit and fixed by `patches/`.

- Test: `ninja -C build/app test-wel && build/app/test-wel`
- Logs: `journalctl --user -u plasma-plasmashell -f`
- Translations: `/usr/lib/qt6/bin/lupdate -no-obsolete -locations none app -extensions qml,cpp,hpp -ts app/i18n/es.ts`
- Engine changes: edit `build/src`, then save them to `patches/` with `git diff` (`git add -N` new files first)
  before running `install.sh`, which resets that tree.
- Release: `git tag v1.2.3 && git push origin v1.2.3`. GitHub Actions builds the package and publishes it.
