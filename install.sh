#!/bin/bash
# Builds and installs everything in the home folder. Needs no root and does not touch Steam.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"

REPO=https://github.com/CaptSilver/wallpaper-engine-kde-plugin
COMMIT=4a7d91bf25a61c88e322460808f3d37db35f3078
ID=com.github.captsilver.wallpaperEngineKde
DATA=${XDG_DATA_HOME:-$HOME/.local/share}
CONF=${XDG_CONFIG_HOME:-$HOME/.config}
QML=$HOME/.local/lib/wallpaper-engine-linux/qml
B=$PWD/build

missing=()
for p in git cmake ninja clang lld qt6-declarative qt6-tools mpv qt6-webengine qt6-webchannel qt6-websockets plasma-workspace libplasma; do
    pacman -Q "$p" >/dev/null 2>&1 || missing+=("$p")
done
if ((${#missing[@]})); then
    echo "Missing packages. Install them and try again:  sudo pacman -S ${missing[*]}" >&2
    exit 1
fi

# Only needed to build: when missing, they are used from build/ without installing them.
ecm=/usr/share/ECM/cmake vk=/usr/include
if ! pacman -Q extra-cmake-modules vulkan-headers >/dev/null 2>&1; then
    ecm=$B/deps/usr/share/ECM/cmake vk=$B/deps/usr/include
    if [[ ! -d $ecm || ! -d $vk/vulkan ]]; then
        mkdir -p "$B/deps" "$B/dl"
        pacman -Sp --print-format '%l' -dd extra-cmake-modules vulkan-headers | while read -r u; do
            f="$B/dl/$(basename "$u")"
            curl -fsSL -o "$f" "$u"
            curl -fsSL -o "$f.sig" "$u.sig"
            pacman-key --verify "$f.sig" "$f" >/dev/null 2>&1 || { echo "Invalid signature: $f" >&2; exit 1; }
            bsdtar -xf "$f" -C "$B/deps"
        done
    fi
fi

if [[ $(git -C "$B/src" rev-parse HEAD 2>/dev/null) != "$COMMIT" ]]; then
    rm -rf "$B/src" "$B/out"
    git init -q "$B/src"
    git -C "$B/src" fetch -q --depth 1 "$REPO" "$COMMIT"
    git -C "$B/src" checkout -q FETCH_HEAD
fi
git -C "$B/src" submodule update -q --init --recursive --depth 1
git -C "$B/src" checkout -q .
git -C "$B/src/src/backend_scene" checkout -q .
git -C "$B/src/src/backend_scene/third_party/glslang" checkout -q .
git -C "$B/src/src/backend_scene" apply "$PWD/patches/0001-scenes.patch"
git -C "$B/src" apply "$PWD/patches/0002-desktop.patch"
git -C "$B/src/src/backend_scene/third_party/glslang" apply "$PWD/patches/0003-glslang.patch"

export CC=clang CXX=clang++ CPATH=$vk
cmake -S "$B/src" -B "$B/out" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld -DVulkan_INCLUDE_DIR="$vk" -DECM_DIR="$ecm" >"$B/cmake.log"
echo "Building the engine (a few minutes the first time)…"
nice ninja -C "$B/out" >"$B/ninja.log" || { tail -30 "$B/ninja.log" >&2; exit 1; }
rm -rf "$B/stage"
DESTDIR=$B/stage cmake --install "$B/out" >/dev/null
cmake -S app -B "$B/app" -G Ninja -DCMAKE_BUILD_TYPE=Release >"$B/app.log"
nice ninja -C "$B/app" >"$B/app-ninja.log" || { tail -30 "$B/app-ninja.log" >&2; exit 1; }

mod=com/github/captsilver/wallpaperEngineKde
rm -rf "$DATA/plasma/wallpapers/$ID" "$QML/$mod" "$DATA/wallpaper-engine-linux"
mkdir -p "$DATA/plasma/wallpapers" "$QML/$(dirname $mod)" "$HOME/.local/bin" \
    "$DATA/applications" "$DATA/knotifications6" "$CONF/environment.d"
cp -r "$B/stage/usr/share/plasma/wallpapers/$ID" "$DATA/plasma/wallpapers/"
cp -r "$B/stage/usr/lib/qt6/qml/$mod" "$QML/$(dirname $mod)/"
cp "$B/stage/usr/share/knotifications6/wek.notifyrc" "$DATA/knotifications6/"
install -m755 "$B/app/wallpaper-engine-linux" "$HOME/.local/bin/"
echo "QML_IMPORT_PATH=$QML\${QML_IMPORT_PATH:+:\$QML_IMPORT_PATH}" >"$CONF/environment.d/60-wallpaper-engine-linux.conf"

icon=preferences-desktop-wallpaper
compgen -G "$DATA/icons/hicolor/*/apps/steam_icon_431960.png" >/dev/null && icon=steam_icon_431960
cat >"$DATA/applications/wallpaper-engine-linux.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Wallpaper Engine (Linux)
Comment=Choose a Wallpaper Engine wallpaper for each screen
Exec=$HOME/.local/bin/wallpaper-engine-linux
Icon=$icon
Categories=Settings;
Keywords=wallpaper;background;desktop;workshop;fondo;
EOF

systemctl --user set-environment "QML_IMPORT_PATH=$QML"
systemctl --user restart plasma-plasmashell.service
echo "Done. Open it from the menu: \"Wallpaper Engine (Linux)\"."
