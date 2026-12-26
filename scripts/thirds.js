/*
    Kara Zones: sets custom tile layouts (Meta+T) to 1/3 + 2/3 or to three
    equal thirds, side by side, through KWin's scripting API. Run by the
    effect and by its settings module, with LAYOUT replaced by "onetwo"
    (1/3 + 2/3), "thirds" or "model" (a copy of the layout of the first
    virtual desktop, on the same screen; that desktop is never changed), and
    MODE by one of:
      "all"     every screen and virtual desktop
      "default" only the layouts still as KWin makes them (1/4, 1/2, 1/4)
      "desktop" every screen of the virtual desktop whose id replaces DESKTOP
      "reset"   (at login) the layouts with no window in their tiles get the
                proportions of LAYOUT back (KWin moves the edges of the tiles
                when tiled windows are resized), only if they are that layout
                (2 or 3 columns, or the shape of the model): never a layout
                made by hand. Desktop 1 gets the saved model back.
      "login"   (at login, "Reset every desktop to this layout at login") every layout with no window in its
                tiles becomes LAYOUT, desktop 1 included with a saved model;
                layouts made by hand are replaced
      "dry"     changes nothing, prints each layout

    SPDX-License-Identifier: GPL-2.0-or-later
*/
const MODE = "%MODE%";
const DESKTOP = "%DESKTOP%";
const LAYOUT = "%LAYOUT%";
// The model saved by the effect (desktop 1 as it was edited with no window
// in its tiles), per screen name, or null: desktop 1 itself gets it back
const MODEL = %MODEL%;
// true: the padding of the layouts is left as it is; false: set to 0
const KEEP_MARGINS = %KEEP_MARGINS%;
const HORIZONTAL = 1; // Tile.LayoutDirection
const VERTICAL = 2;
const RIGHT_EDGE = 4; // Qt::RightEdge
const BOTTOM_EDGE = 8; // Qt::BottomEdge

// Model: how the children of a tile are laid out (side by side or stacked)
function direction(tile) {
    const t = tile.tiles;
    return t.length > 1 && t[1].relativeGeometry.x > t[0].relativeGeometry.x + 0.001 ? HORIZONTAL : VERTICAL;
}

// Moves the far edge (right or bottom) of each child of dst, but the last,
// to where it is in src (same shape)
function matchEdges(src, dst, size) {
    const horizontal = direction(src) === HORIZONTAL;
    let moved = false;
    for (let i = 0; i < src.tiles.length - 1; ++i) {
        const a = src.tiles[i].relativeGeometry;
        const b = dst.tiles[i].relativeGeometry;
        const delta = horizontal ? (a.x + a.width) - (b.x + b.width) : (a.y + a.height) - (b.y + b.height);
        if (Math.abs(delta) > 0.002) {
            dst.tiles[i].resizeByPixels(delta * (horizontal ? size.width : size.height), horizontal ? RIGHT_EDGE : BOTTOM_EDGE);
            moved = true;
        }
    }
    return moved;
}

// Rebuilds in dst (empty) the tiles of src
function copyTiles(src, dst, size) {
    const n = src.tiles.length;
    if (n === 0) {
        return;
    }
    const dir = direction(src);
    dst.split(dir);
    while (dst.tiles.length < n) {
        dst.tiles[dst.tiles.length - 1].split(dir); // a sibling, same direction
    }
    matchEdges(src, dst, size);
    for (let i = 0; i < n; ++i) {
        copyTiles(src.tiles[i], dst.tiles[i], size);
    }
}

function sameShape(a, b) {
    if (a.tiles.length !== b.tiles.length) {
        return false;
    }
    if (a.tiles.length > 1 && direction(a) !== direction(b)) {
        return false;
    }
    for (let i = 0; i < a.tiles.length; ++i) {
        if (!sameShape(a.tiles[i], b.tiles[i])) {
            return false;
        }
    }
    return true;
}

function resetToModel(model, root, size) {
    if (model.tiles.length === 0) {
        return false;
    }
    let moved = matchEdges(model, root, size);
    for (let i = 0; i < model.tiles.length; ++i) {
        moved = resetToModel(model.tiles[i], root.tiles[i], size) || moved;
    }
    return moved;
}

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

// No gap around the windows (KWin's default is 4 px), unless the setting
// keeps it. False if nothing changed.
function removePadding(root) {
    if (KEEP_MARGINS || root.padding === 0) {
        return false;
    }
    root.padding = 0; // its tiles too
    return true;
}

function makeLayout(root, screenWidth, model) {
    removePadding(root);
    while (root.tiles.length > 0) {
        root.tiles[root.tiles.length - 1].remove();
    }
    if (model) {
        copyTiles(model, root, root.absoluteGeometry);
        return;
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

// No window in any tile of the layout (minimized ones count)
function isEmpty(root) {
    return root.tiles.every(function (t) {
        return t.windows.length === 0 && isEmpty(t);
    });
}

// Gives the columns of LAYOUT their widths back, without rebuilding the
// tiles. False if root is not that layout, or already right.
function resetLayout(root, screenWidth) {
    const t = root.tiles;
    const edges = LAYOUT === "onetwo" ? [1 / 3] : [1 / 3, 2 / 3]; // right edges
    if (t.length !== edges.length + 1) {
        return false;
    }
    for (let i = 0; i < t.length; ++i) {
        if (t[i].tiles.length !== 0 || Math.abs(t[i].relativeGeometry.height - 1) > 0.002) {
            return false;
        }
    }
    let moved = false;
    for (let i = 0; i < edges.length; ++i) {
        const g = t[i].relativeGeometry;
        const edge = g.x + g.width;
        if (Math.abs(edge - edges[i]) > 0.002) {
            t[i].resizeByPixels((edges[i] - edge) * screenWidth, RIGHT_EDGE);
            moved = true;
        }
    }
    return moved;
}

// 1/3 + 2/3 or three thirds, as a tile tree (the fields of the tiles)
function builtinLayout() {
    const edges = LAYOUT === "onetwo" ? [0, 1 / 3, 1] : [0, 1 / 3, 2 / 3, 1];
    const tiles = [];
    for (let i = 0; i + 1 < edges.length; ++i) {
        tiles.push({relativeGeometry: {x: edges[i], y: 0, width: edges[i + 1] - edges[i], height: 1}, tiles: []});
    }
    return {relativeGeometry: {x: 0, y: 0, width: 1, height: 1}, tiles: tiles};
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
        let model = null;
        if (LAYOUT === "model") {
            const saved = MODEL && MODEL[screens[s].name];
            model = saved || workspace.rootTile(screens[s], desktops[0]);
            if (!model || model.tiles.length === 0) {
                continue; // nothing to copy
            }
            if (d === 0 && !((MODE === "reset" || MODE === "login") && saved)) {
                if (MODE === "all" || MODE === "desktop" || (MODE === "login" && isEmpty(root))) {
                    changed += removePadding(root) ? 1 : 0;
                }
                continue; // desktop 1 is the model: only put back as saved
            }
        }
        const before = widths(root).join(",");
        if (MODE === "login") {
            // LAYOUT everywhere: the model, or 1/3 + 2/3 or thirds as a tree
            const target = model || builtinLayout();
            let done = false;
            if (isEmpty(root)) {
                done = removePadding(root);
                if (!sameShape(target, root)) {
                    makeLayout(root, screens[s].geometry.width, target);
                    done = true;
                } else if (resetToModel(target, root, root.absoluteGeometry)) {
                    done = true;
                }
            }
            if (done) {
                ++changed;
                console.info("kara-zones: " + screens[s].name + " / " + desktops[d].name + ": " + before + " -> " + widths(root).join(","));
            }
            continue;
        }
        if (MODE === "reset") {
            // Only when no window is left in the tiles (checked first)
            let reset = false;
            if (isEmpty(root)) {
                if (!model) {
                    reset = resetLayout(root, screens[s].geometry.width);
                } else if (sameShape(model, root)) {
                    reset = resetToModel(model, root, root.absoluteGeometry);
                } else if (d === 0) {
                    makeLayout(root, screens[s].geometry.width, model); // reshaped with its windows
                    reset = true;
                }
            }
            if (reset) {
                ++changed;
                console.info("kara-zones: " + screens[s].name + " / " + desktops[d].name + ": " + before + " -> " + widths(root).join(","));
            }
            continue;
        }
        const apply = MODE === "all" || MODE === "desktop" || (MODE === "default" && isKWinDefault(root));
        if (apply) {
            makeLayout(root, screens[s].geometry.width, model);
            ++changed;
        }
        console.info("kara-zones: " + screens[s].name + " / " + desktops[d].name + ": " + before
                     + (apply ? " -> " + widths(root).join(",") : "")
                     + (MODE === "dry" ? (isKWinDefault(root) ? " (KWin default)" : "") : ""));
    }
}
console.info("kara-zones: " + changed + " layout(s) set to " + LAYOUT + " (" + MODE + ")");
