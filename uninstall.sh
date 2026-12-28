#!/bin/bash
# Brings back the original wallpapers and removes everything install.sh added.
# --all also deletes favorites, settings and backups. --force goes on when restoring fails.
set -uo pipefail
DATA=${XDG_DATA_HOME:-$HOME/.local/share}
CONF=${XDG_CONFIG_HOME:-$HOME/.config}
ID=com.github.captsilver.wallpaperEngineKde

"$HOME/.local/bin/wallpaper-engine-linux" --restore || {
    echo "Could not restore the wallpapers. Choose another one in the desktop settings and try again." >&2
    [[ ${1:-} == --force ]] || exit 1
}
rm -rf "$DATA/plasma/wallpapers/$ID" "$DATA/wallpaper-engine-linux" "$HOME/.local/lib/wallpaper-engine-linux"
rm -rf "${XDG_CACHE_HOME:-$HOME/.cache}/wallpaper-engine-linux"
rm -f "$HOME/.local/bin/wallpaper-engine-linux" "$DATA/applications/wallpaper-engine-linux.desktop" \
    "$DATA/knotifications6/wek.notifyrc" "$CONF/environment.d/60-wallpaper-engine-linux.conf"
[[ ${1:-} == --all ]] && rm -rf "$CONF/wallpaper-engine-linux" "$CONF/wekde"
systemctl --user unset-environment QML_IMPORT_PATH
systemctl --user restart plasma-plasmashell.service
echo "Uninstalled."
