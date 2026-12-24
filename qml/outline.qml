/*
    Tiling (snap) preview for KWin 6, for the Kara Zones effect.
    Based on the original by Martin Gräßlin / Kai Uwe Broulik.

    The zone shown is KWin's own: its halves, quarters and maximize at the
    screen edges, or the custom tile under the cursor (Meta+T layout) with
    Shift. This file only draws it.

    Architecture
    ------------
    KWin hides AND DESTROYS the root window of this file as soon as the
    preview should disappear (OutlineVisual::hide), so no exit animation is
    possible there. Here the root window stays empty and invisible; the
    preview is drawn in a second window ("preview"), created without a
    parent, which KWin leaves alone. This makes it possible to:
      - keep the preview after the drop, until the window has taken the size
        of the zone (otherwise the wallpaper shows for an instant);
      - slide the preview from one zone to another.

    Blur: the "preview" window covers the whole screen and is never resized.
    Only the rectangle inside it moves. Its position is published in the
    blurRect property; the C++ effect copies it on every frame into
    kwin_blur, the area blurred by KWin's Blur effect. That blur is
    rectangular, hence the square corners.

    The "preview" window carries the outlinePreview property, which the C++
    effect uses to recognize it, draw it under the dragged window and give
    it its settings ("settings" property, from the Configure button in
    Desktop Effects).

    Original: /usr/share/kwin/outline/plasma/outline.qml
    To go back to the original: delete this file, then log out and back in.

    SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
import QtQuick
import QtQuick.Window as QuickWindow
import org.kde.kwin
import org.kde.kirigami as Kirigami

QuickWindow.Window {
    id: root

    // --- Settings ------------------------------------------------------------
    // Set in System Settings → Desktop Effects → Kara Zones → Configure; the
    // values below are used until the effect has passed them.
    readonly property var cfg: preview && preview.settings ? preview.settings : ({})
    readonly property int colorSource: cfg.ColorSource !== undefined ? cfg.ColorSource : 2 // 0 = accent, 1 = color scheme, 2 = gray (default)
    readonly property real fillOpacity: (cfg.Opacity !== undefined ? cfg.Opacity : 60) / 100
    readonly property bool blurEnabled: cfg.Blur !== undefined ? cfg.Blur : true
    readonly property real borderOpacity: (cfg.BorderOpacity !== undefined ? cfg.BorderOpacity : 35) / 100
    readonly property int margin: cfg.Margin !== undefined ? cfg.Margin : 8 // px gap from the zone edges
    readonly property int moveDuration: cfg.AnimationDuration !== undefined ? cfg.AnimationDuration : 280 // ms

    readonly property real borderWidth: borderOpacity > 0 ? 1 : 0 // px
    readonly property int moveEasing: Easing.OutQuart  // fast start, soft landing
    readonly property int fadeInDuration: Math.min(180, moveDuration)  // ms
    readonly property int fadeOutDuration: Math.min(220, moveDuration) // ms
    readonly property int graceDelay: 90         // ms to wait before the fade-out
    // Preview drawn under the dragged window (setting): its fade-out after
    // the drop is hidden by the window. On top of it, the preview goes away
    // at once when the window is in place.
    readonly property bool underWindow: cfg.PreviewUnderWindow !== undefined ? cfg.PreviewUnderWindow : true
    readonly property int resizeTimeout: 350     // max ms to wait for the window to resize
    // Square corners: KWin's blur is rectangular, rounded corners would leave
    // bare blur showing in each corner
    readonly property real cornerRadius: 0
    // -------------------------------------------------------------------------

    // Colors of the active color scheme (System Settings → Colors); they follow
    // changes made in System Settings
    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    readonly property color accent: Kirigami.Theme.highlightColor
    readonly property color themeBackground: Kirigami.Theme.backgroundColor
    readonly property color baseColor: colorSource === 0 ? accent
        : colorSource === 1 ? themeBackground
        : Qt.rgba(0.20, 0.20, 0.20, 1)
    // Color actually used
    readonly property color previewColor: Qt.rgba(baseColor.r, baseColor.g, baseColor.b, fillOpacity)

    // Root window: controlled (and destroyed) by KWin, never shown.
    flags: Qt.BypassWindowManagerHint | Qt.FramelessWindowHint
    color: "transparent"
    visible: false
    width: 1
    height: 1

    property var preview: null

    property bool animationEnabled: false
    // Under the window, blur only during the drag: after the drop the window
    // covers the preview, and blurring a whole screen (maximize) while the
    // window grows makes it jump. On top of it, the blur stays until the
    // preview goes away.
    property bool blurLive: false
    property real fade: 0

    // Animated geometry of the preview
    property real gx: 0
    property real gy: 0
    property real gw: 1
    property real gh: 1

    // After the drop: the window we wait for to resize, and the target zone
    property var watched: null
    property rect zone: Qt.rect(0, 0, 0, 0)

    function previewShown() {
        return preview !== null && preview.visible;
    }

    // Target zone shrunk by the margin
    function target() {
        const r = outline.geometry;
        const m = Math.min(margin, r.width / 4, r.height / 4);
        return Qt.rect(r.x + m, r.y + m, r.width - 2 * m, r.height - 2 * m);
    }

    function moveTo(r) {
        gx = r.x; gy = r.y; gw = r.width; gh = r.height;
    }

    function jumpTo(r) {
        animationEnabled = false;
        moveTo(r);
        animationEnabled = moveDuration > 0;
    }

    function activate() {
        stopWaiting();
        blurLive = true;
        if (!preview) {
            return;
        }
        if (hideSequence.running || preview.visible) {
            // Zone change: the preview slides from where it is to the new
            // zone
            hideSequence.stop();
            animationEnabled = moveDuration > 0;
            moveTo(target());
        } else {
            const parent = outline.visualParentGeometry;
            if (parent.width > 0 && parent.height > 0) {
                jumpTo(parent);           // starts from the dragged window…
                preview.visible = true;
                moveTo(target());         // …and opens toward the target zone
            } else {
                jumpTo(target());
                preview.visible = true;
            }
        }
        fadeOut.stop();
        fadeIn.from = fade;
        fadeIn.restart();
    }

    function deactivate() {
        fadeIn.stop();
        zone = outline.geometry;
        // Let KWin finish handling the drop before deciding
        Qt.callLater(decideHide);
    }

    function matchesZone(g) {
        return Math.abs(g.x - zone.x) <= 4 && Math.abs(g.y - zone.y) <= 4
            && Math.abs(g.width - zone.width) <= 4 && Math.abs(g.height - zone.height) <= 4;
    }

    // Window dropped but not resized yet: the preview stays visible until the
    // window has taken the size of the zone.
    function decideHide() {
        if (outline.active || !previewShown()) {
            return;
        }
        let wait = false;
        let placed = false; // dropped, and already in the zone
        try {
            const w = Workspace.activeWindow;
            if (w && w.move === false) {
                if (underWindow) {
                    blurLive = false; // dropped: the window covers the preview
                }
                if (matchesZone(w.frameGeometry)) {
                    placed = true;
                } else {
                    watched = w;
                    wait = true;
                }
            }
        } catch (e) {
            console.warn("outline: cannot track the window:", e);
        }
        if (wait) {
            resizeTimer.restart();
        } else if (placed) {
            hideAfterDrop();
        } else {
            hideSequence.restart(); // zone left during the drag: fade-out
        }
    }

    function stopWaiting() {
        watched = null;
        resizeTimer.stop();
    }

    function resizeDone() {
        stopWaiting();
        hideAfterDrop();
    }

    // The window is in its zone
    function hideAfterDrop() {
        if (underWindow) {
            hideSequence.restart(); // the fade-out is hidden by the window
            return;
        }
        hideSequence.stop();
        fade = 0;
        if (preview) {
            preview.visible = false;
        }
        animationEnabled = false;
    }

    Component.onCompleted: {
        // No parent: when KWin destroys the root window, the preview survives.
        preview = previewComponent.createObject(null);
        if (outline.active) {
            activate();
        }
    }

    Connections {
        target: outline
        function onActiveChanged() {
            if (outline.active) {
                root.activate();
            } else {
                root.deactivate();
            }
        }
        function onGeometryChanged() {
            if (outline.active && root.previewShown()) {
                root.moveTo(root.target());
            }
        }
    }

    Connections {
        target: root.watched
        ignoreUnknownSignals: true
        function onFrameGeometryChanged() {
            if (root.watched && root.matchesZone(root.watched.frameGeometry)) {
                root.resizeDone();
            }
        }
    }

    // Safety net: in case the window never takes exactly the size of the zone
    Timer {
        id: resizeTimer
        interval: root.resizeTimeout
        onTriggered: root.resizeDone()
    }

    Behavior on gx { enabled: root.animationEnabled; NumberAnimation { duration: root.moveDuration; easing.type: root.moveEasing } }
    Behavior on gy { enabled: root.animationEnabled; NumberAnimation { duration: root.moveDuration; easing.type: root.moveEasing } }
    Behavior on gw { enabled: root.animationEnabled; NumberAnimation { duration: root.moveDuration; easing.type: root.moveEasing } }
    Behavior on gh { enabled: root.animationEnabled; NumberAnimation { duration: root.moveDuration; easing.type: root.moveEasing } }

    NumberAnimation {
        id: fadeIn
        target: root
        property: "fade"
        to: 1
        duration: root.fadeInDuration
        easing.type: Easing.OutCubic
    }

    SequentialAnimation {
        id: hideSequence
        PauseAnimation { duration: root.graceDelay }
        NumberAnimation {
            id: fadeOut
            target: root
            property: "fade"
            to: 0
            duration: root.fadeOutDuration
            easing.type: Easing.InCubic
        }
        ScriptAction {
            script: {
                if (root.preview) {
                    root.preview.visible = false;
                }
                root.animationEnabled = false;
            }
        }
    }

    Component {
        id: previewComponent

        QuickWindow.Window {
            id: previewWindow

            // Recognized by the C++ effect
            property bool outlinePreview: true

            // Settings, set by the C++ effect (kwinrc, [Effect-karazones])
            property var settings: ({})

            // The whole screen (all screens), fixed: never resized
            readonly property rect area: Workspace.virtualScreenGeometry

            // Area to blur, in window coordinates: the animated rectangle
            // (empty = no blur). The C++ effect passes it to KWin's Blur
            // effect on every frame. The "Blur" effect must be enabled in
            // Desktop Effects.
            property rect blurRect: root.blurEnabled && root.blurLive ? Qt.rect(panel.x, panel.y, panel.width, panel.height) : Qt.rect(0, 0, 0, 0)

            // Transparent to input: it covers the whole screen
            flags: Qt.BypassWindowManagerHint | Qt.FramelessWindowHint | Qt.WindowTransparentForInput
            color: "transparent"
            opacity: root.fade
            visible: false

            x: area.x
            y: area.y
            width: Math.max(1, area.width)
            height: Math.max(1, area.height)

            // Only this rectangle moves
            Item {
                id: panel
                x: root.gx - previewWindow.area.x
                y: root.gy - previewWindow.area.y
                width: Math.max(1, root.gw)
                height: Math.max(1, root.gh)
                opacity: root.fade

                // Background
                Rectangle {
                    anchors.fill: parent
                    radius: Math.min(root.cornerRadius, width / 2, height / 2)
                    color: root.previewColor
                }

                // Border, above the background
                Rectangle {
                    anchors.fill: parent
                    radius: Math.min(root.cornerRadius, width / 2, height / 2)
                    visible: root.borderWidth > 0
                    color: "transparent"
                    border.width: root.borderWidth
                    border.color: Qt.rgba(1, 1, 1, root.borderOpacity)
                }
            }
        }
    }
}
