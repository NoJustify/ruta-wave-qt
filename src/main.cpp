#include "apirequest.h"
#include "app.h"
#include "artprovider.h"
#include "innertube.h"
#include "mediacontrols.h"
#include "player.h"
#include "session.h"
#include "settings.h"
#include "tray.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QQmlExpression>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QTimer>

#ifdef __GLIBC__
#include <malloc.h>
#endif
#ifdef Q_OS_WIN
#include <QProcess>
#include <windows.h>
#else
#include <unistd.h>
#endif

// The whole run of the application. `program` receives the path to start again for a restart.
static int run(int argc, char *argv[], QString &program)
{
#ifdef __GLIBC__
    // A cover is one large block. By default glibc learns to keep such blocks for reuse once the first ones are
    // freed, and after some browsing holds a few hundred megabytes of them. A fixed threshold returns each to the system.
    mallopt(M_MMAP_THRESHOLD, 64 * 1024);
    mallopt(M_TRIM_THRESHOLD, 256 * 1024);
#endif

    // Qt uses the token up; a second start needs it, to let the running copy come to the front.
    const QByteArray activation = qgetenv("XDG_ACTIVATION_TOKEN");

    // The player page is never shown, and Chromium slows down hidden pages. It also pauses a muted one a moment after
    // every play, so with the sound off the music would not go on.
    QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
    flags += " --disable-background-timer-throttling --disable-renderer-backgrounding --disable-features=MediaSessionService,HardwareMediaKeyHandling,PauseBackgroundMutedAudio";
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags.trimmed());

    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication qt(argc, argv);
    QApplication::setApplicationName(QStringLiteral("rutawave"));
    QApplication::setOrganizationName(QStringLiteral("rutawave"));
    QApplication::setApplicationDisplayName(QStringLiteral("RutaWave"));
    QApplication::setApplicationVersion(QStringLiteral(RUTAWAVE_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("rutawave"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/assets/rutawave.svg")));
    QApplication::setQuitOnLastWindowClosed(false);
    program = QCoreApplication::applicationFilePath();
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QCommandLineParser options;
    options.addHelpOption();
    options.addVersionOption();
    options.addPositionalArgument(QStringLiteral("link"), QStringLiteral("https://music.youtube.com/… or rutawave://…"), QStringLiteral("[link]"));
    options.addOption({QStringLiteral("hidden"), QStringLiteral("Start in the tray.")});
    options.process(qt);
    const QString link = options.positionalArguments().value(0);

    // One copy at a time: the web profile cannot be shared. A second start hands its link over and leaves.
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(dataDir);
    QLockFile lock(dataDir + QStringLiteral("/lock"));
    lock.setStaleLockTime(0);
    const QString serverName = QStringLiteral("rutawave-") + QString::number(qHash(dataDir), 16);
    if (!lock.tryLock(100)) {
        QLocalSocket socket;
        socket.connectToServer(serverName);
        if (socket.waitForConnected(2000)) {
#ifdef Q_OS_WIN
            AllowSetForegroundWindow(ASFW_ANY);
#endif
            socket.write(activation + '\n' + link.toUtf8() + '\n');
            socket.waitForBytesWritten(2000);
        }
        return 0;
    }
    QLocalServer::removeServer(serverName);
    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    server.listen(serverName);

    // Declared in dependency order, so they go away in reverse.
    Settings settings(nullptr);
    Session session;
    InnerTube api(&session);
    Player player(&session, &api);
    App app(&settings, &session, &api, &player);
    Tray tray(&app, &player);
    ApiRequest::setApi(&api);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("art"), new ArtProvider);
    engine.setInitialProperties({{QStringLiteral("startHidden"), options.isSet(QStringLiteral("hidden"))}});
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &qt, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("RutaWave", "Main");
    auto *window = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window)
        return 1;

    QObject::connect(&app, &App::showWindow, window, [window] {
        window->show();
        window->raise();
        window->requestActivate();
    });
    // One way to the window, so that the mini player closes too.
    const auto raise = [&app] { emit app.showWindow(); };
    MediaControls *controls = MediaControls::create(&app, &player, window, &player); // goes away with the player it reads
    QObject::connect(controls, &MediaControls::raiseRequested, window, raise);
    QObject::connect(controls, &MediaControls::quitRequested, &qt, &QCoreApplication::quit);
    QObject::connect(&tray, &Tray::showWindow, window, raise);
    QObject::connect(&tray, &Tray::toggleWindow, window, [window, raise] { window->isVisible() && window->isActive() ? window->hide() : raise(); });
    QObject::connect(&tray, &Tray::quit, &qt, &QCoreApplication::quit);
    QObject::connect(&server, &QLocalServer::newConnection, &qt, [&server, &app, raise] {
        QLocalSocket *socket = server.nextPendingConnection();
        QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        QObject::connect(socket, &QLocalSocket::readyRead, socket, [socket, &app, raise] {
            // Two lines: the activation token and the link, either may be empty.
            if (socket->bytesAvailable() > 8192)
                socket->abort();
            if (socket->peek(8192).count('\n') < 2)
                return;
            if (const QByteArray token = socket->readLine().trimmed(); !token.isEmpty())
                qputenv("XDG_ACTIVATION_TOKEN", token); // requestActivate() takes it
            raise();
            if (const QString link = QString::fromUtf8(socket->readLine()).trimmed(); !link.isEmpty())
                app.openLink(link);
        });
    });
    QObject::connect(&app, &App::ready, &player, [&player, &app, link] {
        if (link.isEmpty())
            player.resumeLast();
        else
            app.openLink(link);
    });
    QObject::connect(&qt, &QCoreApplication::aboutToQuit, &player, &Player::savePosition);

#ifndef NDEBUG
    // RUTAWAVE_SCRIPT=file drives the interface for a check. Each line is "seconds|expression" or "seconds|shot file.png".
    if (QFile script(qEnvironmentVariable("RUTAWAVE_SCRIPT")); script.open(QIODevice::ReadOnly)) {
        while (!script.atEnd()) {
            const QString line = QString::fromUtf8(script.readLine()).trimmed();
            const QString action = line.section(QLatin1Char('|'), 1);
            QTimer::singleShot(int(line.section(QLatin1Char('|'), 0, 0).toDouble() * 1000), window, [window, action] {
                if (action.startsWith(QLatin1String("shot "))) {
                    window->grabWindow().save(action.mid(5));
                    return;
                }
                QQmlExpression expression(qmlContext(window), window, action);
                const QVariant value = expression.evaluate();
                qInfo().noquote() << "script:" << action.left(60) << "->" << (expression.hasError() ? expression.error().toString() : value.toString());
            });
        }
    }
#endif
    return qt.exec();
}

int main(int argc, char *argv[])
{
    const bool hadFlags = qEnvironmentVariableIsSet("QTWEBENGINE_CHROMIUM_FLAGS");
    const QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
    QString program;
    const int code = run(argc, argv, program);
    if (code != App::RestartCode)
        return code;

    // Everything is closed and the profile is free. run() adds to the flags again.
    if (hadFlags)
        qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags);
    else
        qunsetenv("QTWEBENGINE_CHROMIUM_FLAGS");
#ifdef Q_OS_UNIX
    // In the same process: a desktop that runs the app as a service would end a child together with its parent.
    const QByteArray path = QFile::encodeName(program);
    execl(path.constData(), path.constData(), static_cast<char *>(nullptr));
    return 1;
#else
    return QProcess::startDetached(program, {}) ? 0 : 1;
#endif
}
