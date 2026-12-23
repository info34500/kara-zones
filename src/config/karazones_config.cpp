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
    }

    void save() override
    {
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
                m_ui.desktopCombo->addItem(name, id);
            }
            arg.endArray();
        }
        const int current = m_ui.desktopCombo->findData(kwinProperty(QStringLiteral("current")).toString());
        if (current >= 0) {
            m_ui.desktopCombo->setCurrentIndex(current);
        }
        m_ui.thirdsButton->setEnabled(m_ui.desktopCombo->count() > 0);
    }

    // The custom tile layouts of the chosen virtual desktop, on every screen,
    // become three equal thirds side by side, at once (KWin saves them)
    void setThirds()
    {
        const QString id = m_ui.desktopCombo->currentData().toString();
        if (id.isEmpty()) {
            return;
        }
        const auto answer = QMessageBox::question(widget(),
                                                  QStringLiteral("Set to Thirds"),
                                                  QStringLiteral("The custom tile layout (Meta+T) of \"%1\" will be replaced with three equal thirds, "
                                                                 "side by side, on every screen. Windows placed in custom tiles move into the third "
                                                                 "under their centre. Continue?")
                                                      .arg(m_ui.desktopCombo->currentText()));
        if (answer == QMessageBox::Yes) {
            KaraZones::runThirdsScript(QStringLiteral("desktop"), this, id);
        }
    }

    Ui::KaraZonesConfig m_ui;
};

} // namespace KWin

K_PLUGIN_CLASS(KWin::KaraZonesConfig)

#include "karazones_config.moc"
