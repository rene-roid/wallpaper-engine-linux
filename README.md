# Wallpaper Engine for KDE Plasma 6, without Proton

A library app for the wallpapers Steam's Wallpaper Engine has downloaded: pick one for each screen, place it,
tune it, and find new ones in the Workshop.

Plasma draws them with [CaptSilver/wallpaper-engine-kde-plugin](https://github.com/CaptSilver/wallpaper-engine-kde-plugin)
(scenes: Vulkan, video: mpv, web: QtWebEngine), pinned to a commit and fixed by `patches/`.
The app in `app/` is C++ and Qt 6. It only reads the Steam folder.

- **Install or update:** `./install.sh`. Everything goes in your home folder, no root. The panel restarts once.
- **Open:** application menu → "Wallpaper Engine (Linux)".
- **Back to the wallpapers you had:** Settings → Maintenance → Restore, or `wallpaper-engine-linux --restore`.
- **Uninstall:** `./uninstall.sh` (`--all` also deletes favorites, settings and backups).

Terminal: `wallpaper-engine-linux --list | --screens | --screen HDMI-A-1 --set ID`.

If a large Qt or Plasma update leaves the wallpaper black, delete `build/out` and run `./install.sh` again.

Settings and the backup of the original Plasma config are in `~/.config/wallpaper-engine-linux/`.
Options of each wallpaper are in `~/.config/wekde/wallpaper/`.

## Workshop

The Workshop tab reads Steam's public page, so searching needs no account. That page leaves out most mature wallpapers:
with "Mature" ticked, the search goes through the running Steam client and shows everything your account can see.
"Download" subscribes through the Steam client too, and Steam does the downloading. Both use the `libsteam_api.so` of any
Linux game you have installed, and Steam shows Wallpaper Engine as running for a moment.
If Valve changes that page, the tab says so and `parse()` in `app/workshop.cpp` needs an update. The library keeps working.

"Remove" cancels the subscription the same way, and Steam deletes the files. It only works for Workshop wallpapers.
A screen that was showing it goes back to the wallpaper it had before.

## Limits

- No editor and no "application" wallpapers. Playlists: only rotating the favorites.
- Cursor effects work while the pointer is over the desktop. Wayland hides it when it is over other windows.
- Zoom and position do not apply to videos played with Qt Multimedia instead of mpv.
- 3401065964 looks slightly paler than the original.
- 1081733658 stays black until its modules are turned on in Properties; its author ships it that way.
- Big scenes take up to 8 s the first time (3441873795 is the slowest).

## Development

- Test: `ninja -C build/app test-wel && build/app/test-wel`
- Logs: `journalctl --user -u plasma-plasmashell -f`
- Translations: `/usr/lib/qt6/bin/lupdate -no-obsolete -locations none app -extensions qml,cpp,hpp -ts app/i18n/es.ts`
- Engine changes: edit `build/src`, then save them to `patches/` with `git diff` (`git add -N` new files first)
  before running `install.sh`, which resets that tree.
