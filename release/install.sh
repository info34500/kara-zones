#!/bin/bash
# Kara Zones, prebuilt for Fedora: installs the effect, its settings module
# and the preview. Run it from the unpacked archive, as your own user (it asks
# for your password through sudo to copy the plugins).
set -e
cd "$(dirname "$0")"

built_for=$(cat KWIN_VERSION)
installed=$(kwin_wayland --version 2>/dev/null | awk '{print $2}')
if [ "$installed" != "$built_for" ]; then
    echo "This package is built for KWin $built_for, but KWin ${installed:-(not found)} is installed."
    echo "A KWin plugin only loads in the exact KWin version it was built for:"
    echo "use the package for your KWin version, or build from source (rebuild.sh)."
    exit 1
fi

plugins=/usr/lib64/qt6/plugins/kwin/effects
sudo install -Dm755 plugins/kwin_karazones.so "$plugins/plugins/kwin_karazones.so"
sudo install -Dm755 plugins/kwin_karazones_config.so "$plugins/configs/kwin_karazones_config.so"

# The preview, where KWin looks for it; a preview already there is kept
dest=~/.local/share/kwin/outline/plasma
mkdir -p "$dest"
[ -f "$dest/outline.qml" ] && cp "$dest/outline.qml" "$dest/outline.qml.bak"
cp outline.qml "$dest/outline.qml"

# Load it now if it is enabled (otherwise KWin loads it when you enable it)
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects unloadEffect s kwin_karazones >/dev/null 2>&1 || true
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects loadEffect s kwin_karazones >/dev/null 2>&1 || true

echo "Kara Zones installed for KWin $built_for."
echo "Next: System Settings → Window Management → Desktop Effects: enable Kara Zones"
echo "and Blur, then log out and back in."
