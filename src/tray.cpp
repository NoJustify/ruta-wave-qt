#include "tray.h"
#include "app.h"
#include "artprovider.h"
#include "player.h"

#include <QGuiApplication>
#include <QNetworkReply>

Tray::Tray(App *app, Player *player, QObject *parent)
    : QObject(parent)
    , m_app(app)
    , m_player(player)
    , m_icon(QIcon(QStringLiteral(":/assets/rutawave.svg")))
{
    m_track = m_menu.addAction(QString());
    m_track->setEnabled(false);
    m_menu.addSeparator();
    m_play = m_menu.addAction(QString(), player, &Player::togglePlay);
    m_menu.addAction(app->t(QStringLiteral("Next")), player, &Player::next);
    m_menu.addAction(app->t(QStringLiteral("Previous")), player, &Player::previous);
    m_menu.addSeparator();
    m_menu.addAction(app->t(QStringLiteral("Show RutaWave")), this, &Tray::showWindow);
    m_menu.addAction(app->t(QStringLiteral("Quit RutaWave")), this, &Tray::quit);
    m_icon.setContextMenu(&m_menu);

    connect(&m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::MiddleClick || (reason == QSystemTrayIcon::Trigger && m_app->settings()->value(QStringLiteral("trayClickToggles")).toBool()))
            m_player->togglePlay();
        else if (reason == QSystemTrayIcon::Trigger)
            emit toggleWindow();
    });
    connect(&m_icon, &QSystemTrayIcon::messageClicked, this, &Tray::showWindow);
    connect(player, &Player::songChanged, this, &Tray::refresh);
    connect(player, &Player::stateChanged, this, &Tray::refresh);
    connect(player, &Player::trackStarted, this, &Tray::notifyTrack);
    connect(app->settings(), &QQmlPropertyMap::valueChanged, this, &Tray::refresh);
    refresh();
}

void Tray::refresh()
{
    const QString line = m_player->hasSong() ? m_player->title() + QStringLiteral(" — ") + m_player->artist() : m_app->t(QStringLiteral("Not playing"));
    m_track->setText(QString(line).replace(QLatin1Char('&'), QLatin1String("&&")));
    m_play->setText(m_app->t(m_player->isPaused() ? QStringLiteral("Play") : QStringLiteral("Pause")));
    m_icon.setToolTip(QStringLiteral("RutaWave\n") + line);
    // Notifications need the icon as well, so it stays while either is on.
    const QQmlPropertyMap *settings = m_app->settings();
    m_icon.setVisible(settings->value(QStringLiteral("showTray")).toBool() || settings->value(QStringLiteral("notifications")).toBool());
}

void Tray::notifyTrack()
{
    // No news in a track the user can already see, or one restored paused.
    if (!m_app->settings()->value(QStringLiteral("notifications")).toBool() || m_player->isPaused() || QGuiApplication::applicationState() == Qt::ApplicationActive)
        return;
    const QString id = m_player->videoId();
    QNetworkReply *reply = ArtProvider::network()->get(QNetworkRequest(QUrl(ArtProvider::sized(m_player->artwork(), 128))));
    connect(reply, &QNetworkReply::finished, this, [this, reply, id] {
        reply->deleteLater();
        if (id != m_player->videoId())
            return;
        QPixmap cover;
        cover.loadFromData(reply->readAll());
        m_icon.showMessage(m_player->title(), m_player->artist(), cover.isNull() ? m_icon.icon() : QIcon(cover), 5000);
    });
}
