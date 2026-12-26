#include "browsersignin.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QTimeZone>
#include <QUrl>
#include <QWebSocket>

namespace {

#ifdef Q_OS_WIN
QString installed(const QString &exe)
{
    for (const char *root : {"HKEY_CURRENT_USER", "HKEY_LOCAL_MACHINE"}) {
        const QSettings paths(QLatin1String(root) + QStringLiteral("\\Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\") + exe, QSettings::NativeFormat);
        const QString path = paths.value(QStringLiteral("Default")).toString().remove(QLatin1Char('"'));
        if (QFile::exists(path))
            return path;
    }
    return {};
}
#endif

} // namespace

BrowserSignIn::BrowserSignIn(QObject *parent)
    : QObject(parent)
    , m_dir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/sign-in"))
{
    QDir(m_dir).removeRecursively(); // left behind if the app was killed during a sign-in
    m_watch.setInterval(1000);
    connect(&m_watch, &QTimer::timeout, this, &BrowserSignIn::closeWhenSignedIn);
    m_poll.setInterval(100);
    connect(&m_poll, &QTimer::timeout, this, &BrowserSignIn::connectToBrowser);
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(20000);
    connect(&m_timeout, &QTimer::timeout, this, [this] { finish({}); });
}

BrowserSignIn::~BrowserSignIn()
{
    if (m_browser) {
        m_browser->disconnect(this);
        m_browser->terminate();
        if (!m_browser->waitForFinished(2000)) {
            m_browser->kill();
            m_browser->waitForFinished(1000);
        }
    }
    // The browser's helper processes may still be writing for a moment.
    for (int i = 0; i < 20 && QDir(m_dir).exists() && !QDir(m_dir).removeRecursively(); ++i)
        QThread::msleep(50);
}

// Only browsers built on Chromium can hand the session over; the default one is preferred. Brave Origin is left out:
// in a new profile it shows its own start page instead of the address it was given.
QString BrowserSignIn::findBrowser()
{
#ifdef Q_OS_WIN
    const QSettings choice(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\https\\UserChoice"), QSettings::NativeFormat);
    const QString preferred = choice.value(QStringLiteral("ProgId")).toString();
    QStringList names{QStringLiteral("msedge.exe"), QStringLiteral("chrome.exe"), QStringLiteral("brave.exe"), QStringLiteral("vivaldi.exe")};
    if (preferred.startsWith(QLatin1String("Chrome")))
        names.move(1, 0);
    else if (preferred.startsWith(QLatin1String("Brave")))
        names.move(2, 0);
    else if (preferred.startsWith(QLatin1String("Vivaldi")))
        names.move(3, 0);
    for (const QString &name : std::as_const(names)) {
        if (const QString path = installed(name); !path.isEmpty())
            return path;
    }
#else
    QStringList names{QStringLiteral("google-chrome-stable"), QStringLiteral("google-chrome"), QStringLiteral("chromium"),
        QStringLiteral("chromium-browser"), QStringLiteral("brave"), QStringLiteral("brave-browser"),
        QStringLiteral("microsoft-edge-stable"), QStringLiteral("vivaldi-stable"), QStringLiteral("vivaldi")};
    QProcess query;
    query.start(QStringLiteral("xdg-settings"), {QStringLiteral("get"), QStringLiteral("default-web-browser")});
    if (query.waitForFinished(2000)) {
        const QString name = QString::fromUtf8(query.readAllStandardOutput()).trimmed().remove(QStringLiteral(".desktop"));
        for (const QString &known : std::as_const(names)) {
            if (name == known || known == name + QLatin1String("-stable")) {
                names.prepend(QString(known));
                break;
            }
        }
    }
    for (const QString &name : std::as_const(names)) {
        if (const QString path = QStandardPaths::findExecutable(name); !path.isEmpty())
            return path;
    }
#endif
    return {};
}

QProcess *BrowserSignIn::run(const QStringList &arguments)
{
    auto *browser = new QProcess(this);
    browser->setStandardOutputFile(QProcess::nullDevice());
    browser->setStandardErrorFile(QProcess::nullDevice());
    // The profile lives for minutes, so it needs no key from the system wallet, which would ask for a password.
    browser->start(m_program, QStringList{QStringLiteral("--user-data-dir=") + QDir::toNativeSeparators(m_dir), QStringLiteral("--no-first-run"),
        QStringLiteral("--no-default-browser-check"), QStringLiteral("--disable-background-mode"), QStringLiteral("--password-store=basic")} + arguments);
    m_browser = browser;
    return browser;
}

bool BrowserSignIn::start(const QUrl &url)
{
    if (isRunning())
        return true;
    m_program = findBrowser();
    if (m_program.isEmpty())
        return false;
    QDir(m_dir).removeRecursively();
    QDir().mkpath(m_dir);
    QFile::setPermissions(m_dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    // A small window without tabs, and nothing attached to it.
    QProcess *browser = run({QStringLiteral("--window-size=520,720"), QStringLiteral("--app=") + url.toString(QUrl::FullyEncoded)});
    connect(browser, &QProcess::finished, this, [this, browser] {
        browser->deleteLater();
        collect();
    });
    connect(browser, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish({});
    });
    m_watch.start();
    return true;
}

// Google sends the user on to YouTube Music only after the sign-in, and the browser notes the visit in its history
// within seconds. Where the file cannot be read (Windows may lock it), the user closes the window by hand.
void BrowserSignIn::closeWhenSignedIn()
{
    QFile history(m_dir + QStringLiteral("/Default/History"));
    if (!history.open(QIODevice::ReadOnly) || !hasReachedMusic(history.readAll()))
        return;
    m_watch.stop();
    if (m_browser)
        m_browser->terminate(); // an orderly exit, which saves the cookies
}

// Google's own pages carry the address too, as "continue=https://music.youtube.com/"; that is not a visit.
bool BrowserSignIn::hasReachedMusic(const QByteArray &history)
{
    static const QByteArray address = "https://music.youtube.com/";
    for (qsizetype at = history.indexOf(address); at >= 0; at = history.indexOf(address, at + 1)) {
        if (at == 0 || history[at - 1] != '=')
            return true;
    }
    return false;
}

// The window is closed: the same browser, now without a window, reads the profile it has just written.
void BrowserSignIn::collect()
{
    m_watch.stop();
    QFile::remove(m_dir + QStringLiteral("/DevToolsActivePort"));
    QProcess *browser = run({QStringLiteral("--headless=new"), QStringLiteral("--remote-debugging-port=0"), QStringLiteral("about:blank")});
    connect(browser, &QProcess::finished, this, [this] { finish({}); });
    connect(browser, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish({});
    });
    m_poll.start();
    m_timeout.start();
}

void BrowserSignIn::connectToBrowser()
{
    QFile file(m_dir + QStringLiteral("/DevToolsActivePort"));
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QList<QByteArray> lines = file.readAll().split('\n'); // the port, then the path
    if (lines.size() < 2 || lines[1].trimmed().isEmpty())
        return;
    m_poll.stop();
    m_socket = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    connect(m_socket, &QWebSocket::connected, this, [this] {
        m_socket->sendTextMessage(QStringLiteral(R"({"id":1,"method":"Storage.getCookies"})"));
    });
    connect(m_socket, &QWebSocket::textMessageReceived, this, [this](const QString &message) {
        const QJsonObject answer = QJsonDocument::fromJson(message.toUtf8()).object();
        if (answer.value(QLatin1String("id")).toInt() == 1)
            finish(parseCookies(answer.value(QLatin1String("result")).toObject().value(QLatin1String("cookies")).toArray()));
    });
    connect(m_socket, &QWebSocket::errorOccurred, this, [this] { finish({}); });
    m_socket->open(QUrl(QStringLiteral("ws://127.0.0.1:") + QString::fromLatin1(lines[0].trimmed()) + QString::fromLatin1(lines[1].trimmed())));
}

void BrowserSignIn::finish(const QList<QNetworkCookie> &cookies)
{
    stop();
    emit finished(cookies);
}

void BrowserSignIn::cancel()
{
    if (m_browser)
        m_browser->terminate();
    stop();
}

void BrowserSignIn::stop()
{
    m_watch.stop();
    m_poll.stop();
    m_timeout.stop();
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->sendTextMessage(QStringLiteral(R"({"id":2,"method":"Browser.close"})"));
        m_socket->flush();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    if (QProcess *browser = m_browser) {
        m_browser = nullptr;
        browser->disconnect(this);
        const auto cleanUp = [this, browser] {
            browser->deleteLater();
            if (!m_browser) // no new sign-in has started meanwhile
                QDir(m_dir).removeRecursively();
        };
        if (browser->state() == QProcess::NotRunning) {
            cleanUp();
        } else {
            connect(browser, &QProcess::finished, this, cleanUp);
            QTimer::singleShot(3000, browser, &QProcess::kill);
        }
    }
}

QList<QNetworkCookie> BrowserSignIn::parseCookies(const QJsonArray &cookies)
{
    QList<QNetworkCookie> result;
    for (const QJsonValue &value : cookies) {
        const QJsonObject from = value.toObject();
        const QString domain = from.value(QLatin1String("domain")).toString();
        const QString host = domain.startsWith(QLatin1Char('.')) ? domain.mid(1) : domain;
        const auto within = [&host](QLatin1String site) { return host == site || host.endsWith(QLatin1Char('.') + site); };
        if (!within(QLatin1String("youtube.com")) && !within(QLatin1String("google.com")))
            continue;
        QNetworkCookie cookie(from.value(QLatin1String("name")).toString().toUtf8(), from.value(QLatin1String("value")).toString().toUtf8());
        cookie.setDomain(domain);
        cookie.setPath(from.value(QLatin1String("path")).toString());
        cookie.setSecure(from.value(QLatin1String("secure")).toBool());
        cookie.setHttpOnly(from.value(QLatin1String("httpOnly")).toBool());
        if (const double expires = from.value(QLatin1String("expires")).toDouble(-1); expires > 0)
            cookie.setExpirationDate(QDateTime::fromSecsSinceEpoch(qint64(expires), QTimeZone::UTC));
        const QString sameSite = from.value(QLatin1String("sameSite")).toString();
        if (sameSite == QLatin1String("None"))
            cookie.setSameSitePolicy(QNetworkCookie::SameSite::None);
        else if (sameSite == QLatin1String("Lax"))
            cookie.setSameSitePolicy(QNetworkCookie::SameSite::Lax);
        else if (sameSite == QLatin1String("Strict"))
            cookie.setSameSitePolicy(QNetworkCookie::SameSite::Strict);
        result.append(cookie);
    }
    return result;
}
