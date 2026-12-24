#!/bin/bash
# Builds the prebuilt Fedora package: dist/kara-zones-<project version>-kwin<KWin version>-fedora<release>.tar.gz and .zip
# (the plugins, the preview, install.sh and uninstall.sh). No sudo needed.
set -e
cd "$(dirname "$0")/.."
kwin=$(kwin_wayland --version | awk '{print $2}')
fedora=$(rpm -E %fedora)
version=$(git describe --tags --always --dirty 2>/dev/null || echo dev)
name="kara-zones-${version}-kwin${kwin}-fedora${fedora}"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

cmake -S . -B "$work/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr >/dev/null
cmake --build "$work/build" -j
DESTDIR="$work/root" cmake --install "$work/build" >/dev/null

pkg="$work/$name"
mkdir -p "$pkg/plugins"
cp "$work/root/usr/lib64/qt6/plugins/kwin/effects/plugins/kwin_karazones.so" "$pkg/plugins/"
cp "$work/root/usr/lib64/qt6/plugins/kwin/effects/configs/kwin_karazones_config.so" "$pkg/plugins/"
cp qml/outline.qml release/install.sh release/uninstall.sh LICENSE "$pkg/"
echo "$kwin" > "$pkg/KWIN_VERSION"
chmod +x "$pkg/install.sh" "$pkg/uninstall.sh"
cat > "$pkg/README.txt" <<TXT
Kara Zones ${version}, prebuilt for Fedora ${fedora} with KWin ${kwin}.
Only for KWin ${kwin}: after a KWin update, install the matching package or
build from source (https://github.com/info34500/kara-zones).

Install:    ./install.sh
            then enable Kara Zones and Blur in System Settings →
            Window Management → Desktop Effects, and log out and back in.
Uninstall:  ./uninstall.sh
TXT

mkdir -p dist
tar -C "$work" -czf "dist/$name.tar.gz" "$name"
rm -f "dist/$name.zip"
(cd "$work" && zip -qry "$OLDPWD/dist/$name.zip" "$name") # keeps the executable bits
echo "dist/$name.tar.gz"
echo "dist/$name.zip"
