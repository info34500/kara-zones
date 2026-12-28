# Kara Zones

A blurred snap preview for **KDE Plasma 6**, for KWin's zones and your
**custom tiles**.

![Blurred preview of a custom tile (the right two thirds) under a window being dragged](screenshot.webp)

Holding **Shift** while dragging a window offers the custom tile under the
cursor (your Meta+T layout), anywhere on the screen. Sliding along the top
edge offers them too, without a key; the sides
keep KWin's halves and quarters, until a window is placed in a custom tile. The
preview is blurred, translucent, slides from zone to zone, and stays under
the dragged window.

## Features

- **Custom tiles with Shift**: the tile under the cursor anywhere on the
  screen, from your Meta+T layout (KWin's own behaviour).
- **KWin's halves, quarters and maximize** at the screen edges.
- **No halves or quarters next to custom tiles**: once a window is placed in
  a custom tile on a screen and virtual desktop, the sides and the top
  corners there offer the custom tile under the cursor too, without a key.
- **Only KWin's zones next to a quarter**: while a window is placed in one of
  KWin's quarters, the custom tiles are not offered on that screen and virtual
  desktop, even with Shift.
- **Custom tiles by sliding along the top edge**: reaching the top edge
  maximizes; sliding along it (100 px) offers the custom tile under the
  cursor, without a key. From one of KWin's top quarters (a top corner, reached from the top
  or the side), sliding along the edge offers the tiles at once.
- **KWin does the tiling**: the window is placed in a real KWin tile, so
  windows side by side share their common edge when resized, and Breeze draws
  square corners (with a tile padding of 0).
- **Blurred, translucent preview** (acrylic look), using KWin's own Blur
  effect, **under the dragged window**, not on top of it (or on top of it,
  as KWin does, in the settings).
- **Smooth transitions**: the preview grows out of the window, then slides
  between zones; it stays in place while the application resizes, so you
  never see the wallpaper.
- **Room for a snapped window** (off by default): snap a window over a
  maximized one, and the maximized one moves to the largest tile, beside it,
  if that tile is free and at least half of the screen. Only for the
  custom tiles: it does not move for KWin's halves and quarters. It is maximized again when
  the snapped window is closed or leaves its tile, or stays resized (a setting).
  A window in KWin's right half does the same when you snap another one to the
  narrower column on the left (the 1/3, for example): it takes the largest
  tile, then goes back to its half.
- **Ctrl when dropping a window**: the window right behind, free, maximized or
  in one of KWin's halves, is resized to fit beside it, for every zone and without any
  setting: the other half for a half, the opposite half for a quarter, the
  largest free tile for a custom tile (the 2/3 for the 1/3, and the reverse). It does not move if another window is
  already there, and goes back to its place when the dropped window goes away.
- **1/3 + 2/3 by default** (or a copy of the layout
  you made on the first virtual desktop, in the settings): applied
  to every virtual desktop, new ones included ("Every desktop"), or to a virtual
  desktop you choose.
- **Proportions back at login**: resizing tiled windows moves the edges of
  the tiles (KWin), and KWin keeps them. The changes stay during the session;
  at the next login, the layouts get their 1/3 + 2/3 or model
  proportions back. A layout made by hand with Meta+T is never touched.
- **Settings in System Settings**: a Configure button next to the effect.

## Requirements

| | |
|---|---|
| Desktop | KDE Plasma 6.8 (KWin **6.8.x**), Wayland session |
| Compositing | OpenGL |
| KWin effect | **Blur** enabled, for the blur (System Settings → Desktop Effects) |
| Build tools | CMake, a C++ compiler, extra-cmake-modules, KWin development headers, KF6 KCMUtils, KConfig, KConfigWidgets and KI18n development files |

Tested on Fedora 45 with KWin 6.8.4. The effect is built for the exact KWin
version installed: your distribution must ship KWin 6.8 (on Debian, that
means testing or unstable; KDE neon and Arch follow Plasma releases).

Fedora:

```bash
sudo dnf install cmake gcc-c++ extra-cmake-modules kwin-devel kf6-kcmutils-devel kf6-kconfig-devel kf6-kconfigwidgets-devel kf6-ki18n-devel
```

Debian, Ubuntu, KDE neon:

```bash
sudo apt install cmake g++ extra-cmake-modules kwin-dev qt6-base-dev qt6-declarative-dev libkf6coreaddons-dev libkf6config-dev libkf6configwidgets-dev libkf6kcmutils-dev libkf6i18n-dev libkf6windowsystem-dev libepoxy-dev libdrm-dev
```

Arch, Manjaro (the development headers ship with the packages themselves):

```bash
sudo pacman -S --needed cmake gcc extra-cmake-modules kwin qt6-base qt6-declarative kcoreaddons kconfig kconfigwidgets kcmutils ki18n kwindowsystem
```

Package names may differ between releases; if CMake reports a missing
package, install the development package that provides it.

## Your tile layout

Press **Meta+T** to edit the layout of the current screen: drag the
separators, split or delete tiles. KWin keeps one layout per screen and per
virtual desktop (and activity). The **padding** of the layout is the gap
around the placed windows; with a padding of 0 the windows touch each other
and the screen edges, and Breeze draws them with square corners. KWin's
default is 4 px; the layouts applied by Kara Zones have a padding of 0, unless
**Keep the margins around windows** is on: each desktop then keeps its own.

In the settings, choose the **Layout** (1/3 + 2/3, or the same as desktop 1), then a
**Virtual desktop** and click **Apply**: the layout of that desktop is
replaced on every screen, after a confirmation, and windows placed in custom
tiles move into the tile under their centre. With **Every desktop** (the
first entry of the list, off by default), Apply gives the layout to every
virtual desktop, and the effect gives it to the new ones: when it starts and
when a virtual desktop or a screen is added, the layouts still as KWin makes
them (1/4, 1/2, 1/4) get it, and a layout you changed is never touched.
Choosing a single desktop and saving the settings turns Every desktop off.
With **Reset every desktop to this layout at login**, every desktop gets the
layout again at each login: a layout made by hand is replaced, and a desktop
with a window already in its tiles is left as it is. Both go through
KWin's own scripting (`scripts/thirds.js`), and KWin saves the layouts
itself.

The preview has its own margin (8 px by default, in the settings), only for
the preview.

## How it works

The zones are KWin's own. With Shift held during a drag, KWin offers the
custom tile under the cursor and drops the window into it: the tile picked,
the placement, the shared edges and the restore size when the window is
dragged out of its tile are all KWin's. On the top edge (5 px from it, as KWin's
maximize zone), the effect adds Shift once the cursor has slid along it. When another window is placed in a custom tile on the screen under
the cursor and the current virtual desktop, the effect also adds Shift at
the left and right edges (20 px, as KWin's own zones) and on the parts of the
top edge where KWin offers its quarters (KWin's corner ratio of the width
from each corner). An edge shared with another screen is left to KWin, as
the window may be going to that screen.

The preview is a QML file (`qml/outline.qml`) that replaces KWin's outline.
It draws the zone in a full-screen window of its own and publishes the area
to blur; the C++ effect paints it right under the dragged window and passes
it the area to blur and the settings.

## Installation

### Prebuilt package for Fedora

The [releases](https://github.com/info34500/kara-zones/releases) page has a
package per KWin version: `kara-zones-<version>-kwin<KWin version>-fedora<release>.tar.gz`
(or `.zip`),
with the two plugins, the preview, `install.sh` and `uninstall.sh`. A KWin
plugin only loads in the exact KWin version it was built for: check yours with
`kwin_wayland --version` and take the matching package (`install.sh` refuses
another one).

```bash
tar -xzf kara-zones-*-kwin6.8.4-fedora45.tar.gz
cd kara-zones-*-kwin6.8.4-fedora45
./install.sh
```

Then enable **Kara Zones** and **Blur** in System Settings → Window
Management → Desktop Effects, and log out and back in. `./uninstall.sh`
removes everything (the previous preview is put back, your tile layouts are
kept). After a KWin update, install the package for the new version, or build
from source.

To make the package yourself: `./release/make-release.sh` (no sudo; the
archive goes to `dist/`).

### From source

```bash
git clone https://github.com/info34500/kara-zones.git
cd kara-zones
./rebuild.sh
./install-qml.sh
```

Then:

1. System Settings → Window Management → Desktop Effects: enable **Kara
   Zones**, and **Blur**.
2. Log out and back in (KWin loads the preview at login).

`install-qml.sh` replaces the preview in
`~/.local/share/kwin/outline/plasma/outline.qml`: a preview already there is
kept as `outline.qml.bak`.

Turning the effect off in Desktop Effects renames the preview to
`outline.qml.disabled`: KDE's own preview comes back at the next login (setting
"Use Plasma's default preview when the effect is turned off", on by default).
Turning it on again puts it back, also at the next login: KWin loads the
preview once per session. Your custom tiles (Meta+T) work either way.

Run `./rebuild.sh` again after every KWin update.

## Settings

System Settings → Window Management → Desktop Effects → Kara Zones →
Configure:

![The Kara Zones settings window](settings.png)

| Setting | Default | |
|---|---|---|
| Slide along the top edge to use your custom tiles | on | reaching the edge still maximizes |
| Slide distance | 100 px | along the top edge before the tiles; 0 = at once, no maximize |
| Layout | 1/3 + 2/3 | or the same as the first virtual desktop: make its layout with Meta+T, then Apply saves it as the model and copies it to the chosen desktops, screen by screen. Desktop 1 gets the model back at each login |
| Virtual desktop, Apply | current desktop | Every desktop: every desktop, new ones included; or the chosen desktop only |
| Reset every desktop to this layout at login | on | layouts made by hand are replaced |
| Keep the margins around windows | off | off: no margin in the layouts applied; on: each desktop keeps the padding set with Meta+T (4 px by default in KWin) |
| Move the maximized window to the largest tile when another window is snapped | off | without Ctrl, when a window is snapped to a custom tile, in any layout. The largest tile must be free and at least half of the screen. A window in the right half also goes there, when the other one is snapped to a narrower column on the left. Not for KWin's halves and quarters |
| Leave it resized when the snapped window goes away | off | off: maximized again (or back in the right half), once no window is snapped beside it |
| Color | gray | or the accent color, or the color scheme background |
| Opacity | 60 % | of the preview color |
| Blur behind the preview | on | the Blur effect must be on |
| Show the preview under the window | on | off: on top of it, as KWin does (the window is seen through the preview) |
| Use Plasma's default preview when the effect is turned off | on | the preview file is renamed to `outline.qml.disabled` while the effect is off; the change shows after logging out and back in; off: Kara Zones' preview stays |
| Border opacity | 35 % | white border, 1 px; 0 = no border |
| Margin | 8 px | gap between the preview and the zone edges |
| Animation duration | 280 ms | 0 = no animation |

The settings are stored in `~/.config/kwinrc`, group `[Effect-karazones]`.

## Uninstall

Remove the two plugins, then the preview:

| Distribution | Plugins |
|---|---|
| Fedora | `sudo rm /usr/lib64/qt6/plugins/kwin/effects/plugins/kwin_karazones.so /usr/lib64/qt6/plugins/kwin/effects/configs/kwin_karazones_config.so` |
| Debian, Ubuntu, KDE neon | `sudo rm /usr/lib/x86_64-linux-gnu/qt6/plugins/kwin/effects/plugins/kwin_karazones.so /usr/lib/x86_64-linux-gnu/qt6/plugins/kwin/effects/configs/kwin_karazones_config.so` |
| Arch, Manjaro | `sudo rm /usr/lib/qt6/plugins/kwin/effects/plugins/kwin_karazones.so /usr/lib/qt6/plugins/kwin/effects/configs/kwin_karazones_config.so` |

On another distribution or architecture, find them with
`find /usr -name 'kwin_karazones*.so'`.

```bash
rm -f ~/.local/share/kwin/outline/plasma/outline.qml ~/.local/share/kwin/outline/plasma/outline.qml.disabled
```

Then log out and back in.

## License

GPL-2.0-or-later. The preview is based on KWin's own outline
(GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL).
