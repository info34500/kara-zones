#!/bin/bash
# Builds and installs the effect and its settings module (run it again after
# every KWin update).
set -e
cd "$(dirname "$0")"
rm -rf build
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j
sudo cmake --install build
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects unloadEffect s kwin_karazones >/dev/null || true
busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects loadEffect s kwin_karazones
echo "Effect built for: $(kwin_wayland --version)"
