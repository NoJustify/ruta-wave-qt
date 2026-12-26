#include "session.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <QWebEngineCookieStore>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineView>

namespace {

bool isGoogleHost(const QUrl &url)
{
    if (url.scheme() != QLatin1String("https"))
        return false;
    const QString host = url.host().toLower();
    static const QStringList allowed{
        QStringLiteral("accounts.google.com"), QStringLiteral("accounts.youtube.com"), QStringLiteral("consent.google.com"),
        QStringLiteral("consent.youtube.com"), QStringLiteral("music.youtube.com"), QStringLiteral("www.youtube.com"),
        QStringLiteral("myaccount.google.com"), QStringLiteral("www.google.com"), QStringLiteral("gds.google.com")};
    // Google hands the session over through a country domain, e.g. accounts.google.com.ua/accounts/SetSID.
    static const QRegularExpression regional(QStringLiteral("^accounts\\.google\\.(com?\\.)?[a-z]{2,3}$"));
    return allowed.contains(host) || (url.path() == QLatin1String("/accounts/SetSID") && regional.match(host).hasMatch());
}

// Keeps the window on Google's own pages.
class GooglePage : public QWebEnginePage {
public:
    using QWebEnginePage::QWebEnginePage;

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType, bool isMainFrame) override { return !isMainFrame || isGoogleHost(url); }
};

QByteArray cookieKey(const QNetworkCookie &cookie)
{
    return cookie.name() + '\n' + cookie.domain().toUtf8() + '\n' + cookie.path().toUtf8();
}

} // namespace

Session::Session(QObject *parent)
    : QObject(parent)
    , m_pageId(QSettings().value(QStringLiteral("account/pageId")).toString())
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/web");
    QDir().mkpath(base);
    QFile::setPermissions(base, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    m_profile = new QWebEngineProfile(QStringLiteral("rutawave"), this);
    m_profile->setPersistentStoragePath(base);
    m_profile->setCachePath(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/web"));
    m_profile->setPersistentCookiesPolicy(QWebEngineProfile::ForcePersistentCookies);
    m_profile->setHttpCacheMaximumSize(256 * 1024 * 1024);
    // Google's sign-in and the player refuse unknown browser names; the engine is Chromium, so say just that.
    static const QRegularExpression engine(QStringLiteral("\\s*QtWebEngine/\\S+"));
    m_profile->setHttpUserAgent(m_profile->httpUserAgent().remove(engine));
    m_profile->settings()->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, false);

    m_settle.setSingleShot(true);
    connect(&m_settle, &QTimer::timeout, this, &Session::refresh);

    QWebEngineCookieStore *store = m_profile->cookieStore();
    connect(store, &QWebEngineCookieStore::cookieAdded, this, [this](const QNetworkCookie &cookie) {
        const QString domain = cookie.domain();
        if (!domain.endsWith(QLatin1String("youtube.com")))
            return;
        m_cookies.insert(cookieKey(cookie), cookie);
        settle();
    });
    connect(store, &QWebEngineCookieStore::cookieRemoved, this, [this](const QNetworkCookie &cookie) {
        m_cookies.remove(cookieKey(cookie));
        settle();
    });
    store->loadAllCookies();
    // There is no "all cookies loaded" signal. When the last run was signed in, wait longer for the session
    // cookie: starting as a guest would throw away the last track and then switch identity.
    m_settle.start(QSettings().value(QStringLiteral("account/signedIn"), false).toBool() ? 5000 : 400);
}

static bool isLive(const QNetworkCookie &cookie)
{
    return cookie.isSessionCookie() || cookie.expirationDate() > QDateTime::currentDateTimeUtc();
}

QByteArray Session::cookieHeader() const
{
    QByteArray header;
    for (const QNetworkCookie &cookie : m_cookies) {
        const QString domain = cookie.domain().startsWith(QLatin1Char('.')) ? cookie.domain().mid(1) : cookie.domain();
        if ((domain != QLatin1String("youtube.com") && domain != QLatin1String("music.youtube.com")) || !isLive(cookie) || cookie.path() != QLatin1String("/"))
            continue;
        if (!header.isEmpty())
            header += "; ";
        header += cookie.name() + '=' + cookie.value();
    }
    return header;
}

QByteArray Session::sapisid() const
{
    for (const QNetworkCookie &cookie : m_cookies) {
        if (cookie.name() == "SAPISID" && isLive(cookie) && (cookie.domain() == QLatin1String(".youtube.com") || cookie.domain() == QLatin1String("youtube.com")))
            return cookie.value();
    }
    return {};
}

void Session::settle()
{
    if (m_ready || !sapisid().isEmpty() || !QSettings().value(QStringLiteral("account/signedIn"), false).toBool())
        m_settle.start(400);
}

void Session::refresh()
{
    const bool signedIn = !sapisid().isEmpty();
    const bool first = !m_ready;
    m_ready = true;
    QSettings().setValue(QStringLiteral("account/signedIn"), signedIn);
    if (signedIn != m_signedIn) {
        m_signedIn = signedIn;
        if (!signedIn && !first)
            setPageId({});
        emit signedInChanged();
        if (!first)
            emit identityChanged();
    }
    if (first)
        emit ready();
}

void Session::setPageId(const QString &pageId)
{
    if (pageId == m_pageId)
        return;
    m_pageId = pageId;
    QSettings().setValue(QStringLiteral("account/pageId"), pageId);
    if (m_signedIn)
        emit identityChanged();
}

void Session::openSignIn()
{
    openWindow(QUrl(QStringLiteral("https://accounts.google.com/ServiceLogin?ltmpl=music&service=youtube&continue=https%3A%2F%2Fmusic.youtube.com%2F")), true);
}

void Session::openWebPrompt(const QUrl &url)
{
    if (isGoogleHost(url))
        openWindow(url, false);
}

void Session::openWindow(const QUrl &url, bool isSignIn)
{
    if (m_window) {
        m_window->raise();
        m_window->activateWindow();
        return;
    }
    auto *window = new QWidget;
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->setWindowTitle(QStringLiteral("Google"));
    window->resize(520, 720);
    auto *layout = new QVBoxLayout(window);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *view = new QWebEngineView(window);
    auto *page = new GooglePage(m_profile, view);
    view->setPage(page);
    layout->addWidget(view);
    m_window = window;

    const auto finish = [this, window = QPointer<QWidget>(window), page, isSignIn] {
        if (!window || page->url().host() != QLatin1String("music.youtube.com") || (isSignIn && sapisid().isEmpty()))
            return;
        window->close();
        if (!isSignIn) // a new account starts afresh
            emit promptFinished();
    };
    connect(page, &QWebEnginePage::loadFinished, window, finish);
    connect(this, &Session::signedInChanged, window, finish);
    page->load(url);
    window->show();
}

void Session::signOut()
{
    m_profile->cookieStore()->deleteAllCookies();
    m_profile->clearHttpCache();
    m_cookies.clear();
    refresh();
}

void Session::expire()
{
    if (!m_signedIn)
        return;
    signOut();
    emit expired();
}
