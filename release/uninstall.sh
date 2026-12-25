#!/bin/bash
# Kara Zones: removes the effect, its settings module and the preview. Run it
# as your own user (it asks for your password through sudo).
set -e

busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects unloadEffect s kwin_karazones >/dev/null 2>&1 || true

plugins=/usr/lib64/qt6/plugins/kwin/effects
sudo rm -f "$plugins/plugins/kwin_karazones.so" "$plugins/configs/kwin_karazones_config.so"

# The preview: the one that was there before is put back, if any
dest=~/.local/share/kwin/outline/plasma
if [ -f "$dest/outline.qml.bak" ]; then
    mv "$dest/outline.qml.bak" "$dest/outline.qml"
    echo "Previous preview restored."
else
    rm -f "$dest/outline.qml"
fi
rm -f "$dest/outline.qml.disabled" # put aside while the effect was off

# The effect is no longer listed: turn it off in the configuration too
if command -v kwriteconfig6 >/dev/null; then
    kwriteconfig6 --file kwinrc --group Plugins --key kwin_karazonesEnabled --delete
fi

echo "Kara Zones removed. Log out and back in."
echo "Your tile layouts (Meta+T) are kept."
