#include "tray.h"
#include "app.h"
#include "artprovider.h"
#include "player.h"
#include "settings.h"

#include <QGuiApplication>
#include <QNetworkReply>
#include <QPainter>
#include <QStyleHints>

namespace {
// The app's own icon, or a one-colour mark like the other tray icons. With nothing chosen, Plasma paints the
// installed theme icon in the panel's colour itself; elsewhere, and in a build that is not installed, the app
// picks light or dark by the system's colour scheme.
QIcon trayIcon(QString choice)
{
    if (choice == QLatin1String("original"))
        return QIcon(QStringLiteral(":/assets/rutawave.svg"));
    if (choice != QLatin1String("light") && choice != QLatin1String("dark")) {
        const QString name = QStringLiteral("rutawave-symbolic");
        if (qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(QLatin1String("KDE")) && QIcon::hasThemeIcon(name))
            return QIcon::fromTheme(name);
        choice = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Light ? QStringLiteral("dark") : QStringLiteral("light");
    }
    const QColor color(choice == QLatin1String("dark") ? QStringLiteral("#232629") : QStringLiteral("#fcfcfc"));
    const QIcon shape(QStringLiteral(":/assets/rutawave-symbolic.svg"));
    QIcon icon;
    for (const int size : {16, 22, 24, 32, 44, 64}) {
        QPixmap pixmap = shape.pixmap(QSize(size, size), 1.0);
        QPainter painter(&pixmap);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(pixmap.rect(), color);
        painter.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}
} // namespace

Tray::Tray(App *app, Player *player, QObject *parent)
    : QObject(parent)
    , m_app(app)
    , m_player(player)
    , m_icon(trayIcon(app->settings()->trayIcon))
    , m_choice(app->settings()->trayIcon)
{
    m_track = m_menu.addAction(QString());
    m_track->setEnabled(false);
    m_menu.addSeparator();
    m_play = m_menu.addAction(QString(), player, &Player::togglePlay);
    m_next = m_menu.addAction(QString(), player, &Player::next);
    m_previous = m_menu.addAction(QString(), player, &Player::previous);
    m_menu.addSeparator();
    m_show = m_menu.addAction(QString(), this, &Tray::showWindow);
    m_quit = m_menu.addAction(QString(), this, &Tray::quit);
    m_icon.setContextMenu(&m_menu);

    connect(&m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::MiddleClick || (reason == QSystemTrayIcon::Trigger && m_app->settings()->trayClickToggles))
            m_player->togglePlay();
        else if (reason == QSystemTrayIcon::Trigger)
#ifdef Q_OS_WIN
            emit togglePlayer();
#else
            emit toggleWindow(); // Plasma has the widget, and on Wayland no window can be put beside the icon
#endif
    });
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] { m_icon.setIcon(trayIcon(m_choice)); });
    connect(app->settings(), &Settings::changed, this, [this] {
        if (const QString choice = m_app->settings()->trayIcon; choice != m_choice) {
            m_choice = choice;
            m_icon.setIcon(trayIcon(choice));
        }
    });
    connect(&m_icon, &QSystemTrayIcon::messageClicked, this, &Tray::showWindow);
    connect(player, &Player::songChanged, this, &Tray::refresh);
    connect(player, &Player::stateChanged, this, &Tray::refresh);
    connect(player, &Player::trackStarted, this, &Tray::notifyTrack);
    connect(app->settings(), &Settings::changed, this, &Tray::refresh);
    connect(app, &App::languageChanged, this, &Tray::refresh);
    refresh();
}

void Tray::refresh()
{
    const QString line = m_player->hasSong() ? m_player->title() + QStringLiteral(" — ") + m_player->artist() : m_app->t(QStringLiteral("Not playing"));
    m_track->setText(QString(line).replace(QLatin1Char('&'), QLatin1String("&&")));
    m_play->setText(m_app->t(m_player->isPaused() ? QStringLiteral("Play") : QStringLiteral("Pause")));
    m_next->setText(m_app->t(QStringLiteral("Next")));
    m_previous->setText(m_app->t(QStringLiteral("Previous")));
    m_show->setText(m_app->t(QStringLiteral("Show RutaWave")));
    m_quit->setText(m_app->t(QStringLiteral("Quit RutaWave")));
    m_icon.setToolTip(QStringLiteral("RutaWave\n") + line);
    // Notifications need the icon as well, so it stays while either is on.
    const Settings *settings = m_app->settings();
    m_icon.setVisible(settings->showTray || settings->notifications);
}

void Tray::notifyTrack()
{
    // No news in a track the user can already see, or one restored paused.
    if (!m_app->settings()->notifications || m_player->isPaused() || QGuiApplication::applicationState() == Qt::ApplicationActive)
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
