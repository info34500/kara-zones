/*
    Kara Zones.

    KWin's zones with a blurred preview under the dragged window, and the
    custom tiles (the layout made with Meta+T). With Shift held during a
    drag, KWin offers the custom tile under the cursor anywhere on the screen
    and drops the window into it: KWin does all the tiling itself (shared
    edges between tiles, square corners with Breeze with a tile padding of 0,
    the restore size). Ctrl (or Alt, or no other key: a setting) works as
    Shift during a drag. By default the screen edges keep KWin's halves,
    quarters and maximize. With the "replace the halves and quarters"
    setting, the effect adds Shift to the pointer moves of a drag that reach
    a screen edge (left, right, top or bottom, corners included): there,
    KWin offers the custom tile under the cursor without Shift, so every tile
    touching an edge can be reached. The top edge no longer maximizes then.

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
#include <outline.h>
#include <window.h>
#include <workspace.h>
#include <core/output.h>
#include <core/rect.h>
#include <core/region.h>

#include <QHash>
#include <QTimer>
#include <QRectF>
#include <QVariant>
#include <QWindow>

#include <memory>

namespace KWin
{

// Adds Shift to the pointer moves of a drag that reach a screen edge, when the
// custom tiles replace KWin's zones there
class EdgeShiftFilter : public InputEventFilter
{
public:
    EdgeShiftFilter()
        : InputEventFilter(InputFilterOrder::Effects) // just before the move filter
    {
    }

    bool replaceQuarters = false;
    Qt::KeyboardModifier extraKey = Qt::ControlModifier; // works as Shift during a drag (NoModifier = none)

    bool pointerMotion(PointerMotionEvent *event) override
    {
        Window *win = workspace()->moveResizeWindow();
        if (!win || !win->isInteractiveMove() || win->isRequestedFullScreen() || !win->isResizable()) {
            return false;
        }
        if (extraKey != Qt::NoModifier && (event->modifiers & extraKey)) {
            event->modifiers |= Qt::ShiftModifier; // the other key: as Shift
        } else if (replaceQuarters && !(event->modifiers & Qt::ShiftModifier) && atEdge(win, event->position)) {
            event->modifiers |= Qt::ShiftModifier;
        }
        return false; // the event goes on to KWin's move filter
    }

    bool keyboardKey(KeyboardKeyEvent *event) override
    {
        // Pressing or releasing the other key during a drag would make KWin's
        // move filter update the drag at once, without Shift: that key is
        // kept from it, and the next pointer move counts it
        if (extraKey == Qt::NoModifier || !dragging()) {
            return false;
        }
        return (extraKey == Qt::ControlModifier && event->key == Qt::Key_Control)
            || (extraKey == Qt::AltModifier && event->key == Qt::Key_Alt);
    }

private:
    static bool dragging()
    {
        const Window *win = workspace()->moveResizeWindow();
        return win && win->isInteractiveMove();
    }

    // KWin's own zones: 20 px from the left and right edges of the usable
    // area, 5 px from its top; the bottom edge too (5 px), so that every
    // tile touching a screen edge can be reached. An edge shared with another
    // screen is left to KWin (the window may be going to that screen).
    static bool atEdge(Window *win, const QPointF &pos)
    {
        const RectF area = workspace()->clientArea(MaximizeArea, win, pos);
        if (!area.contains(pos)) {
            return false;
        }
        if (pos.x() <= area.x() + 20 && !otherScreenAt(QPointF(area.x() - 1, pos.y()))) {
            return true;
        }
        if (pos.x() >= area.x() + area.width() - 20 && !otherScreenAt(QPointF(area.x() + area.width() + 1, pos.y()))) {
            return true;
        }
        if (pos.y() <= area.y() + 5 && !otherScreenAt(QPointF(pos.x(), area.y() - 1))) {
            return true;
        }
        if (pos.y() >= area.y() + area.height() - 5 && !otherScreenAt(QPointF(pos.x(), area.y() + area.height() + 1))) {
            return true;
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
};

class KaraZonesEffect : public Effect
{
    Q_OBJECT

public:
    KaraZonesEffect()
        : m_filter(std::make_unique<EdgeShiftFilter>())
    {
        ZonesSettings::instance(effects->config());
        reconfigure(ReconfigureAll);
        input()->installInputEventFilter(m_filter.get());

        // Layouts still as KWin makes them become thirds: now, and for each
        // new virtual desktop or screen
        m_thirdsTimer.setSingleShot(true);
        m_thirdsTimer.setInterval(1000);
        connect(&m_thirdsTimer, &QTimer::timeout, this, [this]() {
            if (ZonesSettings::autoThirds()) {
                KaraZones::runThirdsScript(QStringLiteral("default"), this);
            }
        });
        connect(effects, &EffectsHandler::desktopAdded, &m_thirdsTimer, qOverload<>(&QTimer::start));
        connect(effects, &EffectsHandler::screenAdded, &m_thirdsTimer, qOverload<>(&QTimer::start));
        m_thirdsTimer.start();

        connect(effects, &EffectsHandler::windowAdded, this, &KaraZonesEffect::slotWindowAdded);
        connect(effects, &EffectsHandler::windowClosed, this, &KaraZonesEffect::slotWindowGone);
        connect(effects, &EffectsHandler::windowDeleted, this, &KaraZonesEffect::slotWindowGone);
        for (EffectWindow *w : effects->stackingOrder()) {
            slotWindowAdded(w);
        }
    }

    ~KaraZonesEffect() override = default; // the filter uninstalls itself

    static bool supported()
    {
        return effects->isOpenGLCompositing();
    }

    void reconfigure(ReconfigureFlags) override
    {
        ZonesSettings::self()->read();
        m_filter->replaceQuarters = ZonesSettings::replaceQuarters();
        switch (ZonesSettings::extraKey()) {
        case ZonesSettings::EnumExtraKey::Control:
            m_filter->extraKey = Qt::ControlModifier;
            break;
        case ZonesSettings::EnumExtraKey::Alt:
            m_filter->extraKey = Qt::AltModifier;
            break;
        default:
            m_filter->extraKey = Qt::NoModifier;
            break;
        }
        if (ZonesSettings::autoThirds() && !m_thirdsTimer.isActive()) {
            m_thirdsTimer.start(); // turned on in the settings
        }
        m_settings = QVariantMap{
            {QStringLiteral("ColorSource"), ZonesSettings::colorSource()},
            {QStringLiteral("Opacity"), ZonesSettings::opacity()},
            {QStringLiteral("Blur"), ZonesSettings::blur()},
            {QStringLiteral("BorderOpacity"), ZonesSettings::borderOpacity()},
            {QStringLiteral("Margin"), ZonesSettings::margin()},
            {QStringLiteral("AnimationDuration"), ZonesSettings::animationDuration()},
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
        if (m_outline && (w->isUserMove() || w == m_parent)) {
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
        if (!m_outline || m_outline->isDeleted()) {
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
    QTimer m_thirdsTimer; // sets KWin's default layouts to thirds
    QVariantMap m_settings; // passed to the preview
    EffectWindow *m_outline = nullptr;
    bool m_blurSynced = false;
    QRectF m_lastBlurRect;
    EffectWindow *m_parent = nullptr;
    bool m_paintedEarly = false;
    Region m_screenRegion;
    QHash<Window *, QSizeF> m_moveSize;
};

KWIN_EFFECT_FACTORY_SUPPORTED(KaraZonesEffect, "metadata.json", return KaraZonesEffect::supported();)

} // namespace KWin

#include "karazones.moc"
