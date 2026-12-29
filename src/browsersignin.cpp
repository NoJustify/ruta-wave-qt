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
#include <QSocketNotifier>

#ifdef Q_OS_UNIX
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#else
#include <QWebSocket>
#endif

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
    removeProfile(); // left behind if the app was killed during a sign-in
    m_watch.setInterval(200);
    connect(&m_watch, &QTimer::timeout, this, &BrowserSignIn::closeWhenSignedIn);
#ifndef Q_OS_UNIX
    m_poll.setInterval(100);
    connect(&m_poll, &QTimer::timeout, this, &BrowserSignIn::connectToBrowser);
#endif
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(20000);
    connect(&m_timeout, &QTimer::timeout, this, [this] { finish({}); });
}

BrowserSignIn::~BrowserSignIn() { stop(); }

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

QProcess *BrowserSignIn::run(const QStringList &arguments, const std::function<void(QProcess *)> &prepare)
{
    auto *browser = new QProcess(this);
    browser->setStandardOutputFile(QProcess::nullDevice());
    browser->setStandardErrorFile(QProcess::nullDevice());
    if (prepare)
        prepare(browser);
    // The profile lives for minutes, so it needs no key from the system wallet, which would ask for a password.
    browser->start(m_program, QStringList{QStringLiteral("--user-data-dir=") + QDir::toNativeSeparators(m_dir), QStringLiteral("--no-first-run"),
        QStringLiteral("--no-default-browser-check"), QStringLiteral("--disable-background-mode"), QStringLiteral("--password-store=basic")} + arguments);
    m_browser = browser;
    return browser;
}

// The browser's helper processes may still be writing for a moment, and Windows keeps their files locked.
void BrowserSignIn::removeProfile()
{
    for (int i = 0; i < 20 && QDir(m_dir).exists() && !QDir(m_dir).removeRecursively(); ++i)
        QThread::msleep(50);
}

bool BrowserSignIn::start(const QUrl &url)
{
    if (isRunning())
        return true;
    m_program = findBrowser();
    if (m_program.isEmpty())
        return false;
    removeProfile();
    QDir().mkpath(m_dir);
    QFile::setPermissions(m_dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    m_visits = {};
    m_logRead = 0;
    // A small window without tabs, and nothing attached to it. The log holds addresses, but no cookies or passwords,
    // and goes away with the profile.
    QProcess *browser = run({QStringLiteral("--window-size=520,720"), QStringLiteral("--log-net-log=") + QDir::toNativeSeparators(m_dir + QStringLiteral("/network.json")),
        QStringLiteral("--app=") + url.toString(QUrl::FullyEncoded)});
    connect(browser, &QProcess::finished, this, [this, browser] {
        browser->deleteLater();
        emit collecting(); // also when the user closed the window
        collect();
    });
    connect(browser, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish({});
    });
    m_watch.start();
    return true;
}

// Google sends the user on to YouTube Music only after the sign-in. The network log tells it at once. The history,
// which the browser writes every ten seconds, is for a browser that keeps no log. Where neither can be read
// (Windows may lock them), the user closes the window by hand.
void BrowserSignIn::closeWhenSignedIn()
{
    bool reached = false;
    QFile log(m_dir + QStringLiteral("/network.json"));
    if (log.open(QIODevice::ReadOnly) && log.seek(m_logRead)) {
        const QByteArray added = log.readAll();
        m_logRead += added.size();
        reached = m_visits.feed(added);
    }
    if (!reached) {
        QFile history(m_dir + QStringLiteral("/Default/History"));
        reached = history.open(QIODevice::ReadOnly) && hasReachedMusic(history.readAll());
    }
    if (!reached)
        return;
    m_watch.stop();
    emit collecting();
    if (QProcess *browser = m_browser) {
        browser->terminate(); // an orderly exit, which saves the cookies
        QTimer::singleShot(5000, browser, &QProcess::kill); // for a browser that does not listen
    }
}

// One event is one line. The page may be asked for more than once, and its cookies come with the answer.
bool VisitLog::feed(const QByteArray &data)
{
    m_rest += data;
    qsizetype from = 0;
    bool answered = false;
    for (qsizetype end = m_rest.indexOf('\n'); end >= 0 && !answered; end = m_rest.indexOf('\n', from)) {
        const QByteArrayView line = QByteArrayView(m_rest).sliced(from, end - from);
        from = end + 1;
        static const QByteArray sourceKey = "\"source\":{\"id\":";
        const qsizetype at = line.lastIndexOf(sourceKey);
        if (at < 0)
            continue;
        const QByteArrayView source = line.sliced(at + sourceKey.size());
        const QByteArrayView id = source.first(qMax<qsizetype>(0, source.indexOf(',')));
        if (line.contains("\"request_type\":\"main frame\"")) {
            static const QByteArray address = "\"url\":\"https://music.youtube.com/";
            if (line.contains(address + '"') || line.contains(address + '?'))
                m_request = id.toByteArray();
            else if (id == m_request)
                m_request.clear(); // sent on to another page
        } else if (!m_request.isEmpty() && id == m_request && line.contains("\"headers\":[\"HTTP/1.1 200")) {
            answered = true;
        }
    }
    m_rest.remove(0, from);
    return answered;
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

void BrowserSignIn::answered(const QByteArray &message)
{
    const QJsonObject answer = QJsonDocument::fromJson(message).object();
    if (answer.value(QLatin1String("id")).toInt() == 1)
        finish(parseCookies(answer.value(QLatin1String("result")).toObject().value(QLatin1String("cookies")).toArray()));
}

#ifdef Q_OS_UNIX

// The window is closed: the same browser, now without a window, reads the profile it has just written. It is asked
// over a pair of pipes that only the two processes hold; a debugging port would be open to every local program.
void BrowserSignIn::collect()
{
    m_watch.stop();
    int toBrowser[2], fromBrowser[2];
    if (::pipe2(toBrowser, O_CLOEXEC) != 0) {
        finish({});
        return;
    }
    if (::pipe2(fromBrowser, O_CLOEXEC) != 0) {
        ::close(toBrowser[0]);
        ::close(toBrowser[1]);
        finish({});
        return;
    }
    // The browser expects its ends as descriptors 3 and 4; ours must not sit there before they are moved.
    const int reads = ::fcntl(toBrowser[0], F_DUPFD_CLOEXEC, 5), writes = ::fcntl(fromBrowser[1], F_DUPFD_CLOEXEC, 5);
    ::close(toBrowser[0]);
    ::close(fromBrowser[1]);
    QProcess *browser = run({QStringLiteral("--headless=new"), QStringLiteral("--remote-debugging-pipe"), QStringLiteral("about:blank")},
                            [reads, writes](QProcess *process) {
                                process->setChildProcessModifier([reads, writes] {
                                    ::dup2(reads, 3);
                                    ::dup2(writes, 4);
                                });
                            });
    ::close(reads);
    ::close(writes);
    m_toBrowser = toBrowser[1];
    m_fromBrowser = fromBrowser[0];
    connect(browser, &QProcess::finished, this, [this] { finish({}); });
    connect(browser, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish({});
    });
    m_notifier = new QSocketNotifier(m_fromBrowser, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, [this] {
        char data[65536];
        const ssize_t count = ::read(m_fromBrowser, data, sizeof data);
        if (count <= 0) {
            if (count == 0 || errno != EINTR)
                finish({});
            return;
        }
        m_answer.append(data, count);
        // Messages end with a zero byte.
        for (qsizetype end = m_answer.indexOf('\0'); end >= 0 && m_notifier; end = m_answer.indexOf('\0')) {
            const QByteArray message = m_answer.left(end);
            m_answer.remove(0, end + 1);
            answered(message);
        }
    });
    static const char request[] = R"({"id":1,"method":"Storage.getCookies"})";
    if (::write(m_toBrowser, request, sizeof request) != ssize_t(sizeof request)) { // with the closing zero
        finish({});
        return;
    }
    m_timeout.start();
}

void BrowserSignIn::closeChannel()
{
    delete m_notifier;
    m_notifier = nullptr;
    if (m_toBrowser >= 0)
        ::close(m_toBrowser);
    if (m_fromBrowser >= 0)
        ::close(m_fromBrowser);
    m_toBrowser = m_fromBrowser = -1;
    m_answer.clear();
}

#else

// Windows: the browser publishes a debugging port in its profile, and is asked over a WebSocket.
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
    connect(m_socket, &QWebSocket::textMessageReceived, this, [this](const QString &message) { answered(message.toUtf8()); });
    connect(m_socket, &QWebSocket::errorOccurred, this, [this] { finish({}); });
    m_socket->open(QUrl(QStringLiteral("ws://127.0.0.1:") + QString::fromLatin1(lines[0].trimmed()) + QString::fromLatin1(lines[1].trimmed())));
}

void BrowserSignIn::closeChannel()
{
    m_poll.stop();
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->abort();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
}

#endif

void BrowserSignIn::finish(const QList<QNetworkCookie> &cookies)
{
    stop();
    emit finished(cookies);
}

void BrowserSignIn::cancel() { stop(); }

// Nothing of the profile is needed any more, so the browser is not asked nicely: it must be gone before its
// files are, and before another sign-in starts in the same folder.
void BrowserSignIn::stop()
{
    m_watch.stop();
    m_timeout.stop();
    closeChannel();
    if (QProcess *browser = m_browser) {
        m_browser = nullptr;
        browser->disconnect(this);
        if (browser->state() != QProcess::NotRunning) {
            browser->kill();
            browser->waitForFinished(3000);
        }
        browser->deleteLater();
    }
    removeProfile();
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
