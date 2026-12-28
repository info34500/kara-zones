/*
    Kara Zones.

    KWin's zones with a blurred preview under the dragged window, and the
    custom tiles (the layout made with Meta+T). With Shift held during a
    drag, KWin offers the custom tile under the cursor anywhere on the screen
    and drops the window into it: KWin does all the tiling itself (shared
    edges between tiles, square corners with Breeze with a tile padding of 0,
    the restore size). On the top edge, reaching it maximizes; sliding
    along it (100 px; from one of KWin's top quarters, at once) offers the
    custom tile under the cursor without a key (setting "TopSlide"). The sides keep KWin's halves and quarters,
    unless another window is placed in a custom tile on that screen and
    virtual desktop: then the sides and the top corners offer the custom tile
    under the cursor too. While a window is placed in one of KWin's quarters
    there, only KWin's zones are offered, even with Shift.

    Room for a snapped window (setting "MakeRoom"): a window placed in a tile
    over a maximized one sends that one to the largest tile, if it is free
    and at least half of the screen (custom tiles only, not KWin's
    halves and quarters); it is maximized again when the snapped window goes away,
    unless "KeepResized" is on. A window in KWin's right half does the same
    for a window snapped to a tile on the left (1/3 + 2/3), and goes back to
    the right half. With Ctrl held when a window is dropped, the window behind
    (maximized, in a half or free) goes beside it for every zone, whatever the
    setting: to the opposite half for KWin's halves and quarters, to the
    largest other free tile, of any size, for the custom tiles.

    Preview under the window: KWin puts its preview window (outline) in a
    layer above all normal windows: while dragging toward an edge, the
    preview covers the dragged window. The effect changes the PAINTING
    ORDER: when the dragged window's turn comes, it paints the preview first
    (with the rest of the effect chain, so with the blur), then the window.
    When the preview's own turn comes later, it is skipped.

    Blur area: the preview window declares a QML property "blurRect" (a
    rectangle, in window coordinates); the effect copies it on every frame
    into the dynamic property "kwin_blur" (of type KWin::RegionF, which QML
    cannot create). KWin's Blur effect then reads its area again.

    Settings: read from kwinrc, group [Effect-karazones] (the Configure
    button in Desktop Effects), and passed to the preview in its "settings"
    property.

    Restore size: when a dragged window is dropped into a zone, KWin
    remembers the size the window had when the drag STARTED, to give it back
    when the window leaves the zone. If the size changed during the drag,
    that memory is wrong; the effect replaces it with the size the window had
    during the drag.

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "thirdsscript.h"
#include "zonessettings.h"

#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <input.h>
#include <input_event.h>
#include <options.h>
#include <outline.h>
#include <virtualdesktops.h>
#include <window.h>
#include <workspace.h>
#include <core/output.h>
#include <core/rect.h>
#include <core/region.h>

#include <KConfig>
#include <KConfigGroup>

#include <QFile>
#include <QHash>
#include <QPointer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTimer>
#include <QRectF>
#include <QVariant>
#include <QWindow>

#include <memory>

namespace KWin
{

// Adds Shift to the pointer moves of a drag once the cursor has slid along
// the top edge, and next to custom tiles
class EdgeShiftFilter : public InputEventFilter
{
public:
    EdgeShiftFilter()
        : InputEventFilter(InputFilterOrder::Effects) // just before the move filter
    {
    }

    bool topSlide = true;      // sliding along the top edge offers the custom tiles
    qreal slideDistance = 100; // px along the top edge before they are offered

    bool pointerMotion(PointerMotionEvent *event) override
    {
        chooseZones(event->position, event->modifiers);
        return false; // the event goes on to KWin's move filter
    }

    // KWin also updates the drag when a key is pressed (Ctrl before the drop,
    // for example): the zone offered must stay the same
    bool keyboardKey(KeyboardKeyEvent *event) override
    {
        const bool modifier = event->key == Qt::Key_Control || event->key == Qt::Key_Shift || event->key == Qt::Key_Alt || event->key == Qt::Key_Meta;
        Window *win = workspace()->moveResizeWindow();
        if (!modifier || !win || !win->isInteractiveMove() || event->state == KeyboardKeyState::Released) {
            return false;
        }
        const QPointF pos = input()->globalPointer();
        Qt::KeyboardModifiers modifiers = input()->keyboardModifiers();
        chooseZones(pos, modifiers);
        win->updateInteractiveMoveResize(pos, modifiers);
        return true; // as KWin's move filter does
    }

private:
    // With Shift in the modifiers, KWin offers the custom tile under the
    // cursor; without, its own zones
    void chooseZones(const QPointF &pos, Qt::KeyboardModifiers &modifiers)
    {
        Window *win = workspace()->moveResizeWindow();
        if (win != m_window) {
            m_window = win; // a new drag
            m_onTop = false;
            m_slid = false;
            m_fromQuarter = false;
        }
        if (!win || !win->isInteractiveMove() || win->isRequestedFullScreen() || !win->isResizable()) {
            return;
        }
        const bool slid = slidAlongEdge(win, pos); // tracked on every move
        if (quarterPlacedHere(win, pos)) {
            modifiers &= ~Qt::ShiftModifier; // KWin's zones only, no custom tiles
            return;
        }
        if (modifiers & Qt::ShiftModifier) {
            return; // Shift held by hand: KWin's own behaviour
        }
        if (topSlide && slid) {
            modifiers |= Qt::ShiftModifier;
        } else if (inQuarterOrHalfZone(win, pos) && customTiledHere(win, pos)) {
            modifiers |= Qt::ShiftModifier; // no halves or quarters next to custom tiles
        }
    }

    // Top edge (5 px, as KWin's maximize zone, away from the 20 px of the
    // sides): true once the cursor has slid along it by slideDistance since it
    // got there; at once when it comes from one of KWin's top quarters (a top
    // corner, reached from the top or the side)
    bool slidAlongEdge(Window *win, const QPointF &pos)
    {
        const RectF area = workspace()->clientArea(MaximizeArea, win, pos);
        const bool inArea = area.contains(pos);
        const bool side = inArea && (pos.x() <= area.x() + 20 || pos.x() >= area.x() + area.width() - 20);
        const bool top = inArea && pos.y() <= area.y() + 5 && !otherScreenAt(QPointF(pos.x(), area.y() - 1));
        if (side) {
            m_fromQuarter = pos.y() <= area.y() + area.height() * options->electricBorderCornerRatio();
            m_onTop = false;
            m_slid = false;
            return false;
        }
        if (!top) {
            m_fromQuarter = false;
            m_onTop = false;
            m_slid = false;
            return false;
        }
        if (!m_onTop) {
            m_onTop = true;
            m_arrivalX = pos.x();
            m_slid = m_fromQuarter || slideDistance <= 0;
            m_fromQuarter = false;
        }
        if (!m_slid && qAbs(pos.x() - m_arrivalX) >= slideDistance) {
            m_slid = true;
        }
        return m_slid;
    }

    // KWin's halves and quarters: the left and right edges (20 px), and the
    // parts of the top edge (5 px) near the corners (KWin's corner ratio of
    // the width). An edge shared with another screen is left to KWin.
    static bool inQuarterOrHalfZone(Window *win, const QPointF &pos)
    {
        const RectF area = workspace()->clientArea(MaximizeArea, win, pos);
        if (!area.contains(pos)) {
            return false;
        }
        const qreal right = area.x() + area.width();
        if (pos.x() <= area.x() + 20) {
            return !otherScreenAt(QPointF(area.x() - 1, pos.y()));
        }
        if (pos.x() >= right - 20) {
            return !otherScreenAt(QPointF(right + 1, pos.y()));
        }
        if (pos.y() <= area.y() + 5 && !otherScreenAt(QPointF(pos.x(), area.y() - 1))) {
            const qreal corner = area.width() * options->electricBorderCornerRatio();
            return pos.x() < area.x() + corner || pos.x() > right - corner;
        }
        return false;
    }

    // Another window placed in a custom tile on the screen under the cursor
    // and the current virtual desktop
    static bool customTiledHere(Window *win, const QPointF &pos)
    {
        LogicalOutput *output = workspace()->outputAt(pos);
        const auto windows = workspace()->windows();
        for (Window *w : windows) {
            if (w != win && !w->isDeleted() && !w->isMinimized() && w->isOnCurrentDesktop() && w->output() == output
                && (w->quickTileMode() & QuickTileFlag::Custom)) {
                return true;
            }
        }
        return false;
    }

    // Another window placed in one of KWin's quarters there, and not hidden
    // behind a maximized window
    static bool quarterPlacedHere(const Window *win, const QPointF &pos)
    {
        const LogicalOutput *output = workspace()->outputAt(pos);
        const auto windows = workspace()->stackingOrder();
        for (auto it = windows.crbegin(); it != windows.crend(); ++it) {
            const Window *w = *it;
            if (w == win || w->isDeleted() || w->isMinimized() || !w->isOnCurrentDesktop() || w->output() != output) {
                continue;
            }
            if (w->requestedMaximizeMode() == MaximizeFull || w->isRequestedFullScreen()) {
                return false;
            }
            const QuickTileMode mode = w->requestedQuickTileMode();
            if (!(mode & QuickTileFlag::Custom) && (mode & (QuickTileFlag::Left | QuickTileFlag::Right)) && (mode & (QuickTileFlag::Top | QuickTileFlag::Bottom))) {
                return true;
            }
        }
        return false;
    }

    static bool otherScreenAt(const QPointF &pos)
    {
        const auto outputs = workspace()->outputs();
        for (const LogicalOutput *output : outputs) {
            if (output->geometryF().contains(pos)) {
                return true;
            }
        }
        return false;
    }

    Window *m_window = nullptr; // the window of the current drag
    bool m_onTop = false;       // the cursor is on the top edge
    qreal m_arrivalX = 0;       // where it got there
    bool m_slid = false;        // it slid along the edge since
    bool m_fromQuarter = false; // it comes from one of KWin's top quarters
};

class KaraZonesEffect : public Effect
{
    Q_OBJECT

public:
    KaraZonesEffect()
        : m_filter(std::make_unique<EdgeShiftFilter>())
    {
        ZonesSettings::instance(effects->config());
        enablePreview(true);
        reconfigure(ReconfigureAll);
        input()->installInputEventFilter(m_filter.get());

        // "Every desktop": the layouts still as KWin makes them (new virtual
        // desktops and screens) get the chosen layout
        m_layoutTimer.setSingleShot(true);
        m_layoutTimer.setInterval(1000);
        connect(&m_layoutTimer, &QTimer::timeout, this, [this]() {
            if (ZonesSettings::autoLayout()) {
                KaraZones::runThirdsScript(QStringLiteral("default"), KaraZones::layoutName(ZonesSettings::layout()), ZonesSettings::keepMargins(), this);
            }
        });
        connect(effects, &EffectsHandler::desktopAdded, &m_layoutTimer, qOverload<>(&QTimer::start));
        connect(effects, &EffectsHandler::screenAdded, &m_layoutTimer, qOverload<>(&QTimer::start));
        m_layoutTimer.start();

        // At login only: the layouts resized with their windows during the
        // last session (KWin moves the edges of the tiles and saves them) get
        // their proportions back, desktop 1 its saved model ("same as desktop
        // 1"). During the session, changes stay.
        // With "Reset every desktop to this layout at login", every desktop
        // gets the layout instead.
        QTimer::singleShot(300, this, [this]() {
            KaraZones::runThirdsScript(ZonesSettings::applyAtLogin() ? QStringLiteral("login") : QStringLiteral("reset"),
                                       KaraZones::layoutName(ZonesSettings::layout()),
                                       ZonesSettings::keepMargins(),
                                       this);
        });

        connect(effects, &EffectsHandler::windowAdded, this, &KaraZonesEffect::slotWindowAdded);
        connect(effects, &EffectsHandler::windowClosed, this, &KaraZonesEffect::slotWindowGone);
        connect(effects, &EffectsHandler::windowDeleted, this, &KaraZonesEffect::slotWindowGone);
        for (EffectWindow *w : effects->stackingOrder()) {
            slotWindowAdded(w);
        }
    }

    ~KaraZonesEffect() override
    {
        // The filter uninstalls itself. Unloaded because the effect was
        // turned off in Desktop Effects (not at logout, nor on a reload): the
        // preview file is put aside, so KDE's own preview comes back at the
        // next login (KWin loads the file once per session). A setting.
        const KConfig kwinrc(QStringLiteral("kwinrc"), KConfig::NoGlobals);
        if (!kwinrc.group(QStringLiteral("Plugins")).readEntry("kwin_karazonesEnabled", false)
            && kwinrc.group(QStringLiteral("Effect-karazones")).readEntry("PlasmaPreviewWhenOff", true)) {
            enablePreview(false);
        }
    }

    static bool supported()
    {
        return effects->isOpenGLCompositing();
    }

    void reconfigure(ReconfigureFlags) override
    {
        ZonesSettings::self()->read();
        KConfigGroup group = effects->config()->group(QStringLiteral("Effect-karazones"));
        if (group.readEntry("SaveModel", false)) {
            group.deleteEntry("SaveModel");
            saveModel();
        }
        m_filter->topSlide = ZonesSettings::topSlide();
        m_filter->slideDistance = ZonesSettings::slideDistance();
        m_makeRoom = ZonesSettings::makeRoom();
        m_keepResized = ZonesSettings::keepResized();
        m_underWindow = ZonesSettings::previewUnderWindow();
        m_paintedEarly = false;
        m_settings = QVariantMap{
            {QStringLiteral("ColorSource"), ZonesSettings::colorSource()},
            {QStringLiteral("Opacity"), ZonesSettings::opacity()},
            {QStringLiteral("Blur"), ZonesSettings::blur()},
            {QStringLiteral("BorderOpacity"), ZonesSettings::borderOpacity()},
            {QStringLiteral("Margin"), ZonesSettings::margin()},
            {QStringLiteral("AnimationDuration"), ZonesSettings::animationDuration()},
            {QStringLiteral("PreviewUnderWindow"), ZonesSettings::previewUnderWindow()},
        };
        applySettings();
    }

    bool isActive() const override
    {
        return m_outline != nullptr;
    }

    int requestedEffectChainPosition() const override
    {
        // Early in the chain: the following effects (and the blur, in
        // drawWindow) still apply to the preview and to the window.
        return 5;
    }

    void prePaintScreen(ScreenPrePaintData &data) override
    {
        syncBlurRegion();
        effects->prePaintScreen(data);
    }

    void prePaintWindow(RenderView *view, EffectWindow *w, WindowPrePaintData &data) override
    {
        // KWin does not paint what an opaque window hides: under the dragged
        // window, the screen then keeps the previous frame (with that window
        // at its old position). The preview, painted right below it, would
        // blur those leftovers. So the window is declared non-opaque while
        // the preview is shown, and everything below it gets painted.
        if (m_underWindow && m_outline && (w->isUserMove() || w == m_parent)) {
            data.setTranslucent();
        }
        effects->prePaintWindow(view, w, data);
    }

    bool paintScreen(const RenderTarget &renderTarget, const RenderViewport &viewport, int mask, const Region &deviceRegion, LogicalOutput *screen) override
    {
        // Each screen is painted separately: reset on every pass.
        m_paintedEarly = false;
        m_screenRegion = deviceRegion;
        return effects->paintScreen(renderTarget, viewport, mask, deviceRegion, screen);
    }

    bool paintWindow(const RenderTarget &renderTarget, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &deviceRegion, WindowPaintData &data) override
    {
        if (!m_underWindow || !m_outline || m_outline->isDeleted()) {
            // Off in the settings: KWin paints its preview on top, as usual
            return effects->paintWindow(renderTarget, viewport, w, mask, deviceRegion, data);
        }

        if (w == m_outline) {
            if (m_paintedEarly) {
                return true; // already painted under the dragged window
            }
            return effects->paintWindow(renderTarget, viewport, w, mask, deviceRegion, data);
        }

        // "Parent" window: the one being dragged. It is remembered after the
        // drop: the preview stays below it while the application resizes,
        // then during its fade-out.
        if (w->isUserMove()) {
            m_parent = w;
        }

        if (w == m_parent && !m_paintedEarly) {
            // 1) the preview, with the rest of the chain (blur included)
            WindowPaintData outlineData;
            outlineData.setOpacity(m_outline->opacity()); // follows the QML fade
            const bool ok = effects->paintWindow(renderTarget, viewport, m_outline, PAINT_WINDOW_TRANSLUCENT, m_screenRegion, outlineData);
            m_paintedEarly = ok;
        }

        // 2) the window itself, on top
        return effects->paintWindow(renderTarget, viewport, w, mask, deviceRegion, data);
    }

private:
    // The preview file (outline.qml): named
    // outline.qml.disabled while the effect is off
    static void enablePreview(bool enable)
    {
        const QString file = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
            + QStringLiteral("/kwin/outline/plasma/outline.qml");
        const QString disabled = file + QStringLiteral(".disabled");
        if (enable) {
            if (QFile::exists(file)) {
                QFile::remove(disabled); // left from an older install
            } else if (QFile::exists(disabled)) {
                QFile::rename(disabled, file);
            }
        } else if (QFile::exists(file)) {
            QFile::remove(disabled);
            QFile::rename(file, disabled);
        }
    }

    // KWin's tiles are QObjects, read through their properties (the tile
    // classes are not part of KWin's public headers)
    static QObject *tileObject(RootTile *tile)
    {
        return reinterpret_cast<QObject *>(tile); // single inheritance from QObject
    }

    static QList<QObject *> childTiles(const QObject *tile)
    {
        QList<QObject *> tiles;
        // QList<KWin::Tile *>, read as a list of variants
        const QVariantList list = tile->property("tiles").value<QVariantList>();
        for (const QVariant &child : list) {
            if (QObject *object = child.value<QObject *>()) {
                tiles.append(object);
            }
        }
        return tiles;
    }

    // Same fields as the tiles in the script: relativeGeometry and tiles
    static QJsonObject tileJson(const QObject *tile)
    {
        const RectF g = tile->property("relativeGeometry").value<RectF>();
        QJsonArray tiles;
        const auto children = childTiles(tile);
        for (const QObject *child : children) {
            tiles.append(tileJson(child));
        }
        return QJsonObject{
            {QStringLiteral("relativeGeometry"),
             QJsonObject{{QStringLiteral("x"), g.x()}, {QStringLiteral("y"), g.y()}, {QStringLiteral("width"), g.width()}, {QStringLiteral("height"), g.height()}}},
            {QStringLiteral("tiles"), tiles},
        };
    }

    // "Same as desktop 1": saves the layout of desktop 1, screen by screen, as
    // the model (kwinrc, [Effect-karazones] Model). Asked by the settings
    // module ("Apply"), through the SaveModel entry.
    void saveModel()
    {
        const QList<VirtualDesktop *> desktops = VirtualDesktopManager::self()->desktops();
        if (desktops.isEmpty()) {
            return;
        }
        QJsonObject model;
        const auto outputs = workspace()->outputs();
        for (LogicalOutput *output : outputs) {
            RootTile *root = workspace()->rootTile(output, desktops.first());
            if (root && !childTiles(tileObject(root)).isEmpty()) {
                model.insert(output->name(), tileJson(tileObject(root)));
            }
        }
        KConfigGroup group = effects->config()->group(QStringLiteral("Effect-karazones"));
        group.writeEntry("Model", QString::fromUtf8(QJsonDocument(model).toJson(QJsonDocument::Compact)));
        group.syncNow(); // read by the settings module right after
    }

    void applySettings()
    {
        if (!m_outline || m_outline->isDeleted()) {
            return;
        }
        if (QWindow *internal = m_outline->internalWindow()) {
            internal->setProperty("settings", m_settings);
        }
    }

    // Copies "blurRect" (QML) into "kwin_blur" (read by the Blur effect)
    void syncBlurRegion()
    {
        if (!m_outline || m_outline->isDeleted()) {
            return;
        }
        QWindow *internal = m_outline->internalWindow();
        if (!internal) {
            return;
        }
        const QVariant value = internal->property("blurRect");
        if (!value.isValid()) {
            return; // preview without blur
        }
        const QRectF rect = value.toRectF();
        if (m_blurSynced && rect == m_lastBlurRect) {
            return;
        }
        m_blurSynced = true;
        m_lastBlurRect = rect;
        if (rect.isEmpty()) {
            // An empty region would mean "the whole window": remove the
            // property instead (no blur)
            internal->setProperty("kwin_blur", QVariant());
        } else {
            internal->setProperty("kwin_blur", QVariant::fromValue(RegionF(RectF(rect))));
        }
    }

    // --- Room for a snapped window (setting "MakeRoom") ---

    struct Room {
        QPointer<Window> window; // was maximized, in a half or free, now beside the snapped one
        const Tile *tile = nullptr; // where it was put (only compared)
        RectF geometry; // of that tile, at that time
        QuickTileMode origin = QuickTileFlag::None; // KWin's half it came from, None: maximized, or free
        RectF freeGeometry; // where it was, if it was free
    };

    static RectF tileGeometry(const Tile *tile, const char *name)
    {
        return reinterpret_cast<const QObject *>(tile)->property(name).value<RectF>();
    }

    static void leafTiles(QObject *tile, QList<QObject *> &leaves)
    {
        const auto children = childTiles(tile);
        if (children.isEmpty()) {
            leaves.append(tile);
        }
        for (QObject *child : children) {
            leafTiles(child, leaves);
        }
    }

    static bool isHere(const Window *w, const LogicalOutput *output)
    {
        return !w->isDeleted() && !w->isMinimized() && w->isOnCurrentDesktop() && w->output() == output;
    }

    static bool sameRect(const RectF &a, const RectF &b)
    {
        return qAbs(a.x() - b.x()) < 2 && qAbs(a.y() - b.y()) < 2 && qAbs(a.width() - b.width()) < 2 && qAbs(a.height() - b.height()) < 2;
    }

    // Still where the effect put it: not moved, resized or closed since
    static bool isUntouched(const Room &room)
    {
        const Window *w = room.window;
        return w && !w->isDeleted() && w->requestedTile() && w->requestedTile() == room.tile
            && sameRect(tileGeometry(w->requestedTile(), "absoluteGeometry"), room.geometry);
    }

    // The tile of a window may have changed. dropped: at the end of a drag
    void updateRoom(Window *win, bool dropped)
    {
        if (win->isDeleted()) {
            return;
        }
        const bool dragged = !dropped && win->isInteractiveMove();
        const Tile *tile = win->requestedTile();
        if (!tile) {
            m_lastTile.remove(win);
            if (!dragged) { // in a drag, it may be dropped into another tile
                closeRoom(win);
            }
            return;
        }
        if (dragged || m_lastTile.value(win) == tile) {
            return;
        }
        m_lastTile.insert(win, tile);
        // Snapped by the user: dropped, or by a shortcut (the active window).
        // KWin also changes tiles by itself when the desktop changes, for the
        // windows on several desktops.
        if (dropped || (win->isActive() && win->desktops().size() == 1)) {
            // Ctrl held at the drop: for every zone, whatever the setting
            const bool ctrl = dropped && (input()->keyboardModifiers() & Qt::ControlModifier);
            if (ctrl || m_makeRoom) {
                makeRoom(win, ctrl);
            } else {
                closeRoom(win);
            }
        }
    }

    static bool isInCustomTile(const Window *w)
    {
        return w->requestedTile() && (w->requestedQuickTileMode() & QuickTileFlag::Custom);
    }

    // Puts the window behind win beside it
    void makeRoom(Window *win, bool ctrl)
    {
        LogicalOutput *output = workspace()->outputAt(tileGeometry(win->requestedTile(), "absoluteGeometry").center());
        const Room previous = m_rooms.value(win);
        if (isUntouched(previous) && isHere(previous.window, output)) {
            // Already beside it: win changed tiles
            if (!putBeside(win, previous, output, ctrl, visibleWindows(output))) {
                closeRoom(win);
            }
            return;
        }
        closeRoom(win);

        const auto windows = visibleWindows(output);
        for (Window *w : windows) {
            if (w == win || w->isRequestedFullScreen() || !w->isResizable()) {
                continue;
            }
            // The topmost window maximized or in a half (without Ctrl: the
            // right half only), or, with Ctrl, a free one
            const bool maximized = w->requestedMaximizeMode() == MaximizeFull;
            const QuickTileMode mode = w->requestedQuickTileMode();
            const bool half = mode == QuickTileMode(QuickTileFlag::Right) || (ctrl && mode == QuickTileMode(QuickTileFlag::Left));
            const bool free = ctrl && isFree(w);
            if (!maximized && !half && !free) {
                continue;
            }
            Room room;
            room.window = w;
            if (half) {
                room.origin = mode;
            } else if (free) {
                room.freeGeometry = w->moveResizeGeometry();
            }
            if (putBeside(win, room, output, ctrl, windows) || !ctrl) {
                return;
            }
        }
    }

    // From the top, down to the first one that hides the others
    static QList<Window *> visibleWindows(const LogicalOutput *output)
    {
        QList<Window *> visible;
        const auto windows = workspace()->stackingOrder();
        for (auto it = windows.crbegin(); it != windows.crend(); ++it) {
            if (!isHere(*it, output)) {
                continue;
            }
            visible.append(*it);
            if ((*it)->requestedMaximizeMode() == MaximizeFull || (*it)->isRequestedFullScreen()) {
                break;
            }
        }
        return visible;
    }

    // An ordinary window, not snapped nor maximized (no dialog, no panel, no
    // window kept out of the task bar)
    static bool isFree(const Window *w)
    {
        return w->isNormalWindow() && !w->isTransient() && !w->isInternal() && !w->skipTaskbar() && w->isMovable()
            && w->requestedMaximizeMode() == MaximizeRestore && w->requestedQuickTileMode() == QuickTileMode(QuickTileFlag::None);
    }

    // Moves other beside win; false if there is no place for it. others: the
    // windows that may already be there.
    bool putBeside(Window *win, Room room, LogicalOutput *output, bool ctrl, const QList<Window *> &others)
    {
        Window *other = room.window;
        const QuickTileMode origin = room.origin;
        if (!ctrl && room.freeGeometry.isValid()) {
            return false; // a free window moves with Ctrl only
        }
        QuickTileMode mode = QuickTileFlag::Custom;
        QPointF position;
        if (isInCustomTile(win)) {
            const QObject *target = ctrl ? otherFreeTile(output, win, other, others) : largestFreeTile(output, win, other);
            // Without Ctrl, the right half only grows to the left, up to win
            if (!target || (!ctrl && origin != QuickTileMode(QuickTileFlag::None) && (origin != QuickTileMode(QuickTileFlag::Right) || !isLeftOf(win->requestedTile(), target)))) {
                return false;
            }
            position = target->property("absoluteGeometry").value<RectF>().center();
        } else {
            // KWin's halves and quarters: with Ctrl only
            if (!ctrl) {
                return false;
            }
            RectF half = output->geometryF();
            const RectF tile = tileGeometry(win->requestedTile(), "absoluteGeometry");
            const QuickTileMode side = win->requestedQuickTileMode();
            if (side & QuickTileFlag::Left) {
                mode = QuickTileFlag::Right;
                half.setLeft(tile.right());
            } else if (side & QuickTileFlag::Right) {
                mode = QuickTileFlag::Left;
                half.setRight(tile.left());
            } else if (side & QuickTileFlag::Top) {
                mode = QuickTileFlag::Bottom;
                half.setTop(tile.bottom());
            } else {
                mode = QuickTileFlag::Top;
                half.setBottom(tile.top());
            }
            if (isTaken(half, output, win, other, others)) {
                return false;
            }
            position = half.center();
        }
        const Tile *before = other->requestedTile();
        other->setQuickTileMode(mode, position);
        const Tile *tile = other->requestedTile();
        if (tile && (tile != before || m_rooms.contains(win))) {
            m_lastTile.insert(other, tile); // not snapped by the user
            room.tile = tile;
            room.geometry = tileGeometry(tile, "absoluteGeometry");
            m_rooms.insert(win, room);
        }
        return true;
    }

    // One of the windows is already snapped in that place (one covers the
    // centre of the other)
    static bool isTaken(const RectF &place, const LogicalOutput *output, const Window *win, const Window *other, const QList<Window *> &others)
    {
        return std::any_of(others.begin(), others.end(), [&](const Window *w) {
            if (w == win || w == other || !isHere(w, output) || !w->requestedTile()) {
                return false;
            }
            const RectF tile = tileGeometry(w->requestedTile(), "absoluteGeometry");
            return place.contains(tile.center()) || tile.contains(place.center());
        });
    }

    // With Ctrl: the largest free tile of the layout, of any size, but win's
    static const QObject *otherFreeTile(LogicalOutput *output, const Window *win, const Window *other, const QList<Window *> &others)
    {
        RootTile *root = workspace()->rootTile(output);
        if (!root) {
            return nullptr;
        }
        QList<QObject *> leaves;
        leafTiles(tileObject(root), leaves);
        const QObject *best = nullptr;
        qreal largest = 0;
        for (const QObject *leaf : std::as_const(leaves)) {
            const RectF g = leaf->property("absoluteGeometry").value<RectF>();
            const qreal area = g.width() * g.height();
            if (leaf != reinterpret_cast<const QObject *>(win->requestedTile()) && area > largest + 1 && !isTaken(g, output, win, other, others)) {
                best = leaf;
                largest = area;
            }
        }
        return best;
    }

    // Two columns as high as the screen: tile (less than half of the screen)
    // on the left edge, target on the right edge
    static bool isLeftOf(const Tile *tile, const QObject *target)
    {
        const RectF left = tileGeometry(tile, "relativeGeometry");
        const RectF right = target->property("relativeGeometry").value<RectF>();
        return left.x() < 0.005 && left.width() < 0.495 && left.height() > 0.995
            && right.x() + right.width() > 0.995 && right.height() > 0.995;
    }

    // The largest tile of the layout, if it is free and at least half of the
    // screen (two tiles may be the largest: two halves)
    static const QObject *largestFreeTile(LogicalOutput *output, const Window *win, const Window *other)
    {
        RootTile *root = workspace()->rootTile(output);
        if (!root) {
            return nullptr;
        }
        QList<QObject *> leaves;
        leafTiles(tileObject(root), leaves);
        const auto area = [](const QObject *tile) {
            const RectF g = tile->property("relativeGeometry").value<RectF>();
            return g.width() * g.height();
        };
        qreal largest = 0;
        for (const QObject *leaf : std::as_const(leaves)) {
            largest = std::max(largest, area(leaf));
        }
        const auto windows = workspace()->windows();
        for (const QObject *leaf : std::as_const(leaves)) {
            if (area(leaf) < std::max(0.495, largest - 0.005)) {
                continue;
            }
            const bool taken = std::any_of(windows.begin(), windows.end(), [&](const Window *w) {
                return w != other && (w == win || isHere(w, output)) && reinterpret_cast<const QObject *>(w->requestedTile()) == leaf;
            });
            if (!taken) {
                return leaf;
            }
        }
        return nullptr;
    }

    // The snapped window is gone: the other one is maximized again (or back
    // in its half, or where it was), unless it was moved or resized since, or the setting
    // leaves it as it is
    void closeRoom(Window *win)
    {
        const Room room = m_rooms.take(win);
        if (m_keepResized || !isUntouched(room)) {
            return;
        }
        // Another window is still snapped beside it (in tiles of the same
        // kind): it stays until that one is gone too
        const auto windows = workspace()->windows();
        for (Window *w : windows) {
            if (w != win && w != room.window && isHere(w, room.window->output()) && w->requestedTile() && isInCustomTile(w) == isInCustomTile(room.window)
                && !room.geometry.contains(tileGeometry(w->requestedTile(), "absoluteGeometry").center()) && !m_rooms.contains(w)) {
                m_rooms.insert(w, room);
                return;
            }
        }
        if (room.freeGeometry.isValid()) {
            room.window->setQuickTileMode(QuickTileFlag::None, room.geometry.center());
            room.window->moveResize(room.freeGeometry);
        } else if (room.origin == QuickTileMode(QuickTileFlag::None)) {
            room.window->maximize(MaximizeFull);
        } else {
            room.window->setQuickTileMode(room.origin, room.geometry.center());
        }
    }

    // Size of a window while it is being dragged, and fix of KWin's restore
    // size when it is dropped into a zone
    void watchMoves(Window *win)
    {
        connect(win, &Window::interactiveMoveResizeStarted, this, [this, win]() {
            if (win->isInteractiveMove()) {
                m_parent = win->effectWindow(); // the new dragged window
            }
        });
        connect(win, &Window::interactiveMoveResizeStepped, this, [this, win](const RectF &geometry) {
            if (win->isInteractiveMove()) {
                m_moveSize.insert(win, geometry.size());
            }
        });
        // Emitted at the very end of the drop, after KWin has tiled or
        // maximized the window and stored its restore geometry
        connect(win, &Window::interactiveMoveResizeFinished, this, [this, win]() {
            const auto it = m_moveSize.constFind(win);
            if (it == m_moveSize.constEnd()) {
                return;
            }
            const QSizeF size = it.value();
            m_moveSize.erase(it);
            if (!win->requestedTile() && win->requestedMaximizeMode() == MaximizeRestore) {
                return; // dropped outside any zone: nothing to restore later
            }
            RectF restore = win->geometryRestore();
            if (!restore.isValid()) {
                return;
            }
            if (qAbs(restore.width() - size.width()) < 1 && qAbs(restore.height() - size.height()) < 1) {
                return; // already right
            }
            restore.setSize(size);
            win->setGeometryRestore(restore);
        });

        // Room for a snapped window
        if (win->requestedTile()) {
            m_lastTile.insert(win, win->requestedTile());
        }
        connect(win, &Window::requestedTileChanged, this, [this, win]() {
            // Once KWin is done with the change
            QTimer::singleShot(0, this, [this, w = QPointer<Window>(win)]() {
                if (w) {
                    updateRoom(w, false);
                }
            });
        });
        connect(win, &Window::interactiveMoveResizeFinished, this, [this, win]() {
            updateRoom(win, true);
        });
    }

    void slotWindowAdded(EffectWindow *w)
    {
        if (Window *win = w->window()) {
            watchMoves(win);
        }
        // The QML draws the preview in an internal window of its own, marked
        // with the "outlinePreview" property (KWin's own preview window,
        // isOutline(), is destroyed every time it is hidden).
        const QWindow *internal = w->internalWindow();
        if (w->isOutline() || (internal && internal->property("outlinePreview").toBool())) {
            m_outline = w;
            applySettings();
            m_blurSynced = false; // the blur area is sent again on the next frame
        }
    }

    void slotWindowGone(EffectWindow *w)
    {
        m_moveSize.remove(w->window());
        m_lastTile.remove(w->window());
        closeRoom(w->window());
        if (w == m_outline) {
            // The preview may be recreated: keep the parent window, otherwise
            // the new preview would be painted over the window just dropped.
            m_outline = nullptr;
            m_paintedEarly = false;
        }
        if (w == m_parent) {
            m_parent = nullptr;
        }
    }

    std::unique_ptr<EdgeShiftFilter> m_filter;
    QTimer m_layoutTimer; // "Every desktop": KWin's default layouts get the chosen one
    QVariantMap m_settings; // passed to the preview
    EffectWindow *m_outline = nullptr;
    bool m_blurSynced = false;
    QRectF m_lastBlurRect;
    EffectWindow *m_parent = nullptr;
    bool m_underWindow = true; // setting: the preview under the dragged window
    bool m_paintedEarly = false;
    Region m_screenRegion;
    QHash<Window *, QSizeF> m_moveSize;
    bool m_makeRoom = false; // setting: room for a snapped window
    bool m_keepResized = false; // setting: not maximized again afterwards
    QHash<Window *, Room> m_rooms; // by snapped window
    QHash<Window *, const Tile *> m_lastTile; // only compared
};

KWIN_EFFECT_FACTORY_SUPPORTED(KaraZonesEffect, "metadata.json", return KaraZonesEffect::supported();)

} // namespace KWin

#include "karazones.moc"
