# Kara Zones

A blurred snap preview for **KDE Plasma 6**, for KWin's zones and your
**custom tiles**.

![Blurred preview of a custom tile (the right two thirds) under a window being dragged](screenshot.webp)

Holding **Shift** (or **Ctrl**) while dragging a window offers the custom tile under the
cursor (your Meta+T layout), anywhere on the screen. By default the screen
edges keep KWin's halves, quarters and maximize; a setting replaces them
with the custom tile under the cursor at every screen edge, without Shift. The
preview is blurred, translucent, slides from zone to zone, and stays under
the dragged window.

## Features

- **Custom tiles with Shift**: the tile under the cursor anywhere on the
  screen, from your Meta+T layout (KWin's own behaviour). **Ctrl** works the
  same way (or Alt, in the settings).
- **KWin's halves, quarters and maximize** at the screen edges by default.
- **Or the custom tiles at the edges, without Shift**: a setting replaces
  KWin's zones with the custom tile under the cursor at the left, right, top
  and bottom edges and in the corners, so every tile touching an edge can be
  reached (a tile in the middle by the top or bottom edge). The top edge no
  longer maximizes then.
- **KWin does the tiling**: the window is placed in a real KWin tile, so
  windows side by side share their common edge when resized, and Breeze draws
  square corners (with a tile padding of 0).
- **Blurred, translucent preview** (acrylic look), using KWin's own Blur
  effect, **under the dragged window**, not on top of it.
- **Smooth transitions**: the preview grows out of the window, then slides
  between zones; it stays in place while the application resizes, so you
  never see the wallpaper.
- **Thirds by default**: the custom tile layouts still as KWin makes them
  (1/4, 1/2, 1/4) become three equal thirds, on every screen and virtual
  desktop, new ones included. A button in the settings sets every layout to
  thirds.
- **Settings in System Settings**: a Configure button next to the effect.

## Requirements

| | |
|---|---|
| Desktop | KDE Plasma 6.8 (KWin **6.8.x**), Wayland session |
| Compositing | OpenGL |
| KWin effect | **Blur** enabled, for the blur (System Settings → Desktop Effects) |
| Build tools | CMake, a C++ compiler, extra-cmake-modules, KWin development headers, KF6 KCMUtils, KConfig, KConfigWidgets and KI18n development files |

Tested on Fedora 45 with KWin 6.8.4.

On Fedora:

```bash
sudo dnf install cmake gcc-c++ extra-cmake-modules kwin-devel kf6-kcmutils-devel kf6-kconfig-devel kf6-kconfigwidgets-devel kf6-ki18n-devel
```

## Your tile layout

Press **Meta+T** to edit the layout of the current screen: drag the
separators, split or delete tiles. KWin keeps one layout per screen and per
virtual desktop (and activity). The **padding** of the layout is the gap
around the placed windows; with a padding of 0 the windows touch each other
and the screen edges, and Breeze draws them with square corners.

Kara Zones sets the layouts still as KWin makes them (1/4, 1/2, 1/4) to
three equal thirds when it starts and when a virtual desktop or a screen is
added; a layout you changed is never touched. The **Set Every Layout to
Thirds** button in the settings replaces every layout, after a confirmation:
windows placed in custom tiles move into the third under their centre. Both
go through KWin's own scripting (`scripts/thirds.js`), and KWin saves the
layouts itself. A layout you set by hand to exactly 1/4, 1/2, 1/4 looks like
KWin's own and is set to thirds too: turn the option off to keep it.

The preview has its own margin (8 px by default, in the settings), only for
the preview.

## How it works

The zones are KWin's own. With Shift held during a drag, KWin offers the
custom tile under the cursor and drops the window into it: the tile picked,
the placement, the shared edges and the restore size when the window is
dragged out of its tile are all KWin's. Ctrl (or Alt) held during a drag
is turned into Shift for KWin; pressing or releasing it during the drag
counts at the next pointer move. When the custom tiles replace the
zones, the effect adds Shift to the pointer moves of a drag that reach a
screen edge (20 px from the left and right edges, as KWin's own zones, and
5 px from the top and bottom edges), so KWin offers the custom tile there.

An edge shared with another screen is left to KWin, as the window may be
going to that screen.

The preview is a QML file (`qml/outline.qml`) that replaces KWin's outline.
It draws the zone in a full-screen window of its own and publishes the area
to blur; the C++ effect paints it right under the dragged window and passes
it the area to blur and the settings.

## Installation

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

Run `./rebuild.sh` again after every KWin update.

## Settings

System Settings → Window Management → Desktop Effects → Kara Zones →
Configure:

| Setting | Default | |
|---|---|---|
| Replace KWin's zones with the custom tiles at the screen edges | off | on: the four edges and the corners offer the custom tile under the cursor, without Shift; the top edge no longer maximizes |
| Also with this key instead of Shift | Ctrl | or Alt, or none; Meta is left out, as it starts window moves |
| Set KWin's default layouts to thirds | on | the layouts still 1/4, 1/2, 1/4 become thirds |
| Color | accent color | or the color scheme background, or gray |
| Opacity | 60 % | of the preview color |
| Blur | on | blurs what is below the preview |
| Border opacity | 35 % | white border, 1 px; 0 = no border |
| Margin | 8 px | gap between the preview and the zone edges |
| Animation duration | 280 ms | 0 = no animation |

The settings are stored in `~/.config/kwinrc`, group `[Effect-karazones]`.

## Uninstall

```bash
sudo rm /usr/lib64/qt6/plugins/kwin/effects/plugins/kwin_karazones.so /usr/lib64/qt6/plugins/kwin/effects/configs/kwin_karazones_config.so
rm ~/.local/share/kwin/outline/plasma/outline.qml
```

Then log out and back in.

## License

GPL-2.0-or-later. The preview is based on KWin's own outline
(GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL).
