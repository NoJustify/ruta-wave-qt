#include "session.h"

#include "browsersignin.h"

#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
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

bool isSessionDomain(const QString &domain)
{
    return domain == QLatin1String("youtube.com") || domain.endsWith(QLatin1String(".youtube.com")) || domain == QLatin1String("google.com") || domain.endsWith(QLatin1String(".google.com"));
}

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
    // The player refuses unknown browser names; the engine is Chromium, so say just that.
    static const QRegularExpression engine(QStringLiteral("\\s*QtWebEngine/\\S+"));
    m_profile->setHttpUserAgent(m_profile->httpUserAgent().remove(engine));
    m_profile->settings()->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, false);

    m_browser = new BrowserSignIn(this);
    connect(m_browser, &BrowserSignIn::collecting, this, &Session::signInCollecting);
    connect(m_browser, &BrowserSignIn::finished, this, &Session::adopt);

    m_settle.setSingleShot(true);
    m_settle.setInterval(400); // cookies come in bursts
    connect(&m_settle, &QTimer::timeout, this, [this] {
        save();
        refresh();
    });

    connect(m_profile, &QWebEngineProfile::clearHttpCacheCompleted, this, [this] { m_clearing = false; });
    QWebEngineCookieStore *store = m_profile->cookieStore();
    connect(store, &QWebEngineCookieStore::cookieAdded, this, [this](const QNetworkCookie &cookie) {
        if (!isSessionDomain(cookie.domain()))
            return;
        m_cookies.insert(cookieKey(cookie), cookie);
        m_settle.start();
    });
    // Removals are not listened to: writing a cookie the engine already holds is reported as a removal with nothing
    // added back, and the session would be lost. Cookies leave this list when they expire or the user signs out;
    // a session ended by the server is noticed by its refusals.

    // The engine opens its cookie store only with the first page, and does not report the cookies it finds
    // there. The session must be known at launch, so the app keeps its own list beside the engine's.
    m_file = base + QStringLiteral("/session");
    QFile file(m_file);
    if (file.open(QIODevice::ReadOnly)) {
        while (!file.atEnd()) {
            for (const QNetworkCookie &cookie : QNetworkCookie::parseCookies(file.readLine().trimmed())) {
                if (cookie.isSessionCookie() || cookie.expirationDate() > QDateTime::currentDateTimeUtc())
                    m_cookies.insert(cookieKey(cookie), cookie);
            }
        }
    }
    pushCookies();
    QTimer::singleShot(0, this, &Session::refresh);
}

// Every page must be gone before its profile.
Session::~Session()
{
    delete m_window;
    delete m_flush;
    if (m_settle.isActive()) // a change of the last moments
        save();
    // Qt crashes when a profile goes while its cache is being emptied.
    if (m_clearing) {
        QEventLoop loop;
        connect(m_profile, &QWebEngineProfile::clearHttpCacheCompleted, &loop, &QEventLoop::quit);
        QTimer::singleShot(3000, &loop, &QEventLoop::quit);
        loop.exec(QEventLoop::ExcludeUserInputEvents);
    }
}

void Session::save() const
{
    QSaveFile file(m_file);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    for (const QNetworkCookie &cookie : m_cookies)
        file.write(cookie.toRawForm() + '\n');
    file.commit();
}

// Gives the web profile the app's cookies; they wait there until the first page.
void Session::pushCookies()
{
    for (QNetworkCookie cookie : std::as_const(m_cookies)) {
        const QString domain = cookie.domain();
        QUrl origin;
        origin.setScheme(QStringLiteral("https"));
        origin.setHost(domain.startsWith(QLatin1Char('.')) ? domain.mid(1) : domain);
        if (!domain.startsWith(QLatin1Char('.')))
            cookie.setDomain({}); // belongs to this host alone
        m_profile->cookieStore()->setCookie(cookie, origin);
    }
}

// A blank page for a moment, so that the engine writes the changes down now and not with the next song.
void Session::flushCookies()
{
    delete m_flush;
    auto *page = new QWebEnginePage(m_profile, this);
    m_flush = page;
    connect(page, &QWebEnginePage::loadFinished, page, [page] { QTimer::singleShot(2000, page, &QObject::deleteLater); });
    page->load(QUrl(QStringLiteral("about:blank")));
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

void Session::refresh()
{
    const bool signedIn = !sapisid().isEmpty();
    const bool first = !m_ready;
    m_ready = true;
    if (signedIn != m_signedIn) {
        m_signedIn = signedIn;
        emit signedInChanged();
        if (!first)
            emit identityChanged();
    }
    if (!signedIn)
        setPageId({}); // a channel of the account that is gone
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

bool Session::openSignIn()
{
    return m_browser->start(QUrl(QStringLiteral("https://accounts.google.com/ServiceLogin?ltmpl=music&service=youtube&continue=https%3A%2F%2Fmusic.youtube.com%2F")));
}

void Session::cancelSignIn() { m_browser->cancel(); }

void Session::adopt(const QList<QNetworkCookie> &cookies)
{
    const bool signedIn = std::any_of(cookies.begin(), cookies.end(), [](const QNetworkCookie &cookie) {
        return cookie.name() == "SAPISID" && cookie.domain() == QLatin1String(".youtube.com");
    });
    if (signedIn) {
        const bool another = m_signedIn; // signed in again while the old session still looked alive
        m_cookies.clear();
        m_profile->cookieStore()->deleteAllCookies(); // nothing of the guest or of another account
        for (const QNetworkCookie &cookie : cookies)
            m_cookies.insert(cookieKey(cookie), cookie);
        pushCookies();
        flushCookies();
        save();
        refresh();
        if (another) { // refresh() saw no change, but the account may be a different one
            m_pageId.clear();
            QSettings().remove(QStringLiteral("account/pageId"));
            emit identityChanged();
        }
    }
    emit signInFinished(signedIn);
}

void Session::openWebPrompt(const QUrl &url)
{
    if (!isGoogleHost(url))
        return;
    if (m_window) {
        m_window->raise();
        m_window->activateWindow();
        return;
    }
    auto *window = new QWidget;
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->setWindowTitle(QStringLiteral("YouTube"));
    window->resize(520, 720);
    auto *layout = new QVBoxLayout(window);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *view = new QWebEngineView(window);
    auto *page = new GooglePage(m_profile, view);
    view->setPage(page);
    layout->addWidget(view);
    m_window = window;

    connect(page, &QWebEnginePage::loadFinished, window, [this, window, page] {
        if (page->url().host() != QLatin1String("music.youtube.com"))
            return;
        window->close();
        emit promptFinished();
    });
    page->load(url);
    window->show();
}

void Session::signOut()
{
    m_profile->cookieStore()->deleteAllCookies();
    m_clearing = true;
    m_profile->clearHttpCache();
    m_cookies.clear();
    flushCookies();
    save();
    refresh();
}

void Session::expire()
{
    if (!m_signedIn)
        return;
    signOut();
    emit expired();
}
