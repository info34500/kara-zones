/*
    Kara Zones: settings module (Configure button in System Settings →
    Window Management → Desktop Effects). The settings are stored in kwinrc,
    group [Effect-karazones]; on save the effect reads them again.

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "thirdsscript.h"
#include "ui_karazones_config.h"
#include "zonessettings.h"

#include <KCModule>
#include <KConfigGroup>
#include <KSharedConfig>
#include <KPluginFactory>

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QMessageBox>

namespace KWin
{

class KaraZonesConfig : public KCModule
{
    Q_OBJECT

public:
    KaraZonesConfig(QObject *parent, const KPluginMetaData &data)
        : KCModule(parent, data)
    {
        m_ui.setupUi(widget());
        ZonesSettings::instance(QStringLiteral("kwinrc"));
        addConfig(ZonesSettings::self(), widget()); // the kcfg_ widgets
        connect(m_ui.thirdsButton, &QPushButton::clicked, this, &KaraZonesConfig::setThirds);
        loadDesktops();
        // "Every desktop" (first entry) or a desktop: saved as AutoLayout
        connect(m_ui.desktopCombo, &QComboBox::activated, this, [this]() {
            setNeedsSave(true);
        });
    }

    void load() override
    {
        KCModule::load();
        if (ZonesSettings::autoLayout()) {
            m_ui.desktopCombo->setCurrentIndex(0);
        } else {
            selectCurrentDesktop();
        }
    }

    void defaults() override
    {
        KCModule::defaults();
        selectCurrentDesktop(); // "Every desktop" is off by default
        setNeedsSave(true);
    }

    void save() override
    {
        ZonesSettings::setAutoLayout(m_ui.desktopCombo->currentIndex() == 0);
        KCModule::save();
        // The effect reads its settings again
        QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"),
                                                              QStringLiteral("/Effects"),
                                                              QStringLiteral("org.kde.kwin.Effects"),
                                                              QStringLiteral("reconfigureEffect"));
        message << QStringLiteral("kwin_karazones");
        QDBusConnection::sessionBus().send(message);
    }

private:
    static QVariant kwinProperty(const QString &name)
    {
        QDBusMessage get = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"),
                                                          QStringLiteral("/VirtualDesktopManager"),
                                                          QStringLiteral("org.freedesktop.DBus.Properties"),
                                                          QStringLiteral("Get"));
        get << QStringLiteral("org.kde.KWin.VirtualDesktopManager") << name;
        const QDBusMessage reply = QDBusConnection::sessionBus().call(get);
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
            return {};
        }
        return reply.arguments().constFirst().value<QDBusVariant>().variant();
    }

    // KWin's virtual desktops (position, id, name), the current one selected
    void loadDesktops()
    {
        m_ui.desktopCombo->clear();
        m_ui.desktopCombo->addItem(QStringLiteral("Every desktop"), QString());
        const QVariant desktops = kwinProperty(QStringLiteral("desktops"));
        if (desktops.canConvert<QDBusArgument>()) {
            const QDBusArgument arg = desktops.value<QDBusArgument>();
            arg.beginArray();
            while (!arg.atEnd()) {
                uint position = 0;
                QString id;
                QString name;
                arg.beginStructure();
                arg >> position >> id >> name;
                arg.endStructure();
                if (m_ui.desktopCombo->count() == 1) {
                    // The model layout is named after the first desktop
                    m_ui.kcfg_Layout->setItemText(2, QStringLiteral("same as %1").arg(name));
                }
                m_ui.desktopCombo->addItem(name, id);
            }
            arg.endArray();
        }
    }

    void selectCurrentDesktop()
    {
        const int current = m_ui.desktopCombo->findData(kwinProperty(QStringLiteral("current")).toString());
        m_ui.desktopCombo->setCurrentIndex(current > 0 ? current : 0);
    }

    // The chosen virtual desktop (or every one, with "Every desktop") gets the
    // layout chosen in the list, on every screen, at once (KWin saves it)
    void setThirds()
    {
        const bool all = m_ui.desktopCombo->currentIndex() == 0;
        const QString id = m_ui.desktopCombo->currentData().toString();
        if (!all && id.isEmpty()) {
            return;
        }
        const int layout = m_ui.kcfg_Layout->currentIndex();
        const QString target = all ? QStringLiteral("Every virtual desktop") : QStringLiteral("\"%1\"").arg(m_ui.desktopCombo->currentText());
        const auto answer = QMessageBox::question(widget(),
                                                  QStringLiteral("Apply the Layout"),
                                                  QStringLiteral("%1 gets the layout %2 on every screen. Continue?")
                                                      .arg(target, m_ui.kcfg_Layout->currentText()));
        if (answer != QMessageBox::Yes) {
            return;
        }
        if (layout == 2) {
            // "Same as desktop 1": the effect saves desktop 1 as it is now as
            // the model (copied now, and put back on desktop 1 at login)
            KSharedConfig::Ptr kwinrc = KSharedConfig::openConfig(QStringLiteral("kwinrc"), KConfig::NoGlobals);
            KConfigGroup group = kwinrc->group(QStringLiteral("Effect-karazones"));
            group.writeEntry("SaveModel", true);
            group.syncNow();
            QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"),
                                                                  QStringLiteral("/Effects"),
                                                                  QStringLiteral("org.kde.kwin.Effects"),
                                                                  QStringLiteral("reconfigureEffect"));
            message << QStringLiteral("kwin_karazones");
            QDBusConnection::sessionBus().call(message); // waits: the model is saved on return
        }
        KaraZones::runThirdsScript(all ? QStringLiteral("all") : QStringLiteral("desktop"), KaraZones::layoutName(layout), m_ui.kcfg_KeepMargins->isChecked(), this, id);
    }

    Ui::KaraZonesConfig m_ui;
};

} // namespace KWin

K_PLUGIN_CLASS(KWin::KaraZonesConfig)

#include "karazones_config.moc"
