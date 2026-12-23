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

#include <QDBusConnection>
#include <QDBusMessage>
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
    // Every custom tile layout, on every screen and virtual desktop, becomes
    // three equal thirds side by side, at once (KWin saves them)
    void setThirds()
    {
        const auto answer = QMessageBox::question(widget(),
                                                  QStringLiteral("Set Every Layout to Thirds"),
                                                  QStringLiteral("The custom tile layouts (Meta+T) of every screen and virtual desktop will be replaced "
                                                                 "with three equal thirds, side by side. Windows placed in custom tiles move into the third "
                                                                 "under their centre. Continue?"));
        if (answer == QMessageBox::Yes) {
            KaraZones::runThirdsScript(QStringLiteral("all"), this);
        }
    }

    Ui::KaraZonesConfig m_ui;
};

} // namespace KWin

K_PLUGIN_CLASS(KWin::KaraZonesConfig)

#include "karazones_config.moc"
