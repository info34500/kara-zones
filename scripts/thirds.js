/*
    Kara Zones: sets custom tile layouts (Meta+T) to 1/3 + 2/3 or to three
    equal thirds, side by side, through KWin's scripting API. Run by the
    effect and by its settings module, with LAYOUT replaced by "onetwo"
    (1/3 + 2/3) or "thirds", and MODE by one of:
      "all"     every screen and virtual desktop
      "default" only the layouts still as KWin makes them (1/4, 1/2, 1/4)
      "desktop" every screen of the virtual desktop whose id replaces DESKTOP
      "dry"     changes nothing, prints each layout

    SPDX-License-Identifier: GPL-2.0-or-later
*/
const MODE = "%MODE%";
const DESKTOP = "%DESKTOP%";
const LAYOUT = "%LAYOUT%";
const HORIZONTAL = 1; // Tile.LayoutDirection
const RIGHT_EDGE = 4; // Qt::RightEdge

function widths(root) {
    return root.tiles.map(function (t) {
        const g = t.relativeGeometry;
        return t.tiles.length > 0 ? "[" + widths(t).join(",") + "]" : (Math.round(g.width * 1000) / 1000);
    });
}

// KWin's own layout: three tiles side by side, 1/4, 1/2 and 1/4 wide
function isKWinDefault(root) {
    const expected = [0.25, 0.5, 0.25];
    const tiles = root.tiles;
    if (tiles.length !== 3) {
        return false;
    }
    for (let i = 0; i < 3; ++i) {
        const g = tiles[i].relativeGeometry;
        if (tiles[i].tiles.length !== 0 || Math.abs(g.width - expected[i]) > 0.002 || Math.abs(g.height - 1) > 0.002) {
            return false;
        }
    }
    return true;
}

function makeLayout(root, screenWidth) {
    while (root.tiles.length > 0) {
        root.tiles[root.tiles.length - 1].remove();
    }
    root.split(HORIZONTAL);           // 1/2, 1/2
    if (LAYOUT === "onetwo") {
        root.tiles[0].resizeByPixels(-screenWidth / 6, RIGHT_EDGE); // 1/3, 2/3
        return;
    }
    root.tiles[1].split(HORIZONTAL);  // 1/2, 1/4, 1/4
    const t = root.tiles;
    t[0].resizeByPixels(-screenWidth / 6, RIGHT_EDGE);  // 1/3, 5/12, 1/4
    const g = t[1].relativeGeometry;
    t[1].resizeByPixels((2 / 3 - (g.x + g.width)) * screenWidth, RIGHT_EDGE); // 1/3, 1/3, 1/3
}

let changed = 0;
const screens = workspace.screens;
const desktops = workspace.desktops;
for (let s = 0; s < screens.length; ++s) {
    for (let d = 0; d < desktops.length; ++d) {
        if (MODE === "desktop" && desktops[d].id !== DESKTOP) {
            continue;
        }
        const root = workspace.rootTile(screens[s], desktops[d]);
        if (!root) {
            continue;
        }
        const before = widths(root).join(",");
        const apply = MODE === "all" || MODE === "desktop" || (MODE === "default" && isKWinDefault(root));
        if (apply) {
            makeLayout(root, screens[s].geometry.width);
            ++changed;
        }
        console.info("kara-zones: " + screens[s].name + " / " + desktops[d].name + ": " + before
                     + (apply ? " -> " + widths(root).join(",") : "")
                     + (MODE === "dry" ? (isKWinDefault(root) ? " (KWin default)" : "") : ""));
    }
}
console.info("kara-zones: " + changed + " layout(s) set to " + LAYOUT + " (" + MODE + ")");
