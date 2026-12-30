#include "app.h"
#include "artprovider.h"
#include "innertube.h"
#include "player.h"
#include "session.h"
#include "settings.h"

#include <cmath>
#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QGuiApplication>
#include <QImageReader>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QPainter>
#include <QPalette>
#include <QProcess>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <QUrlQuery>
#include <QWindow>

namespace {

QString bare(const QString &id) { return id.startsWith(QLatin1String("VL")) ? id.mid(2) : id; }

QVariantMap pageRoute(const char *page, const QString &browseId = {}, const QString &params = {})
{
    return {{QStringLiteral("page"), QString::fromLatin1(page)}, {QStringLiteral("browseId"), browseId}, {QStringLiteral("params"), params}};
}

#ifdef Q_OS_WIN
const QString kRunKey = QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run");
#else
QString autostartFile() { return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/autostart/rutawave.desktop"); }
#endif

} // namespace

App::App(Settings *settings, Session *session, InnerTube *api, Player *player, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_session(session)
    , m_api(api)
    , m_player(player)
{
    s_instance = this;
    connect(settings, &Settings::changed, this, &App::updateTheme);
    // Queued: the control that was clicked gets its texts anew as well.
    connect(settings, &Settings::changed, this, [this] {
        if (!loadLanguage())
            return;
        reloadPlaylists();
        emit languageChanged();
        emit themesChanged(); // their names
    }, Qt::QueuedConnection);
    loadLanguage();
    updateTheme();
    qApp->installEventFilter(this);

    connect(session, &Session::ready, this, [this] {
        loadAccount();
        reloadPlaylists();
        emit signedInChanged();
        emit ready();
    });
    connect(session, &Session::identityChanged, this, [this] {
        if (m_edits.size() > 1) // the one in flight ends by itself; the rest belonged to the previous account
            m_edits.resize(1);
        m_playlists.clear();
        loadAccount();
        reloadPlaylists();
        emit signedInChanged();
        emit identityChanged();
    });
    connect(session, &Session::expired, this, [this] { emit toast(t(QStringLiteral("Your session expired. Sign in again."))); });
    connect(player, &Player::songChanged, this, &App::updateTheme);
    connect(player, &Player::notice, this, [this](const QString &key) {
        if (key == QLatin1String("Sign in to like songs"))
            emit signInPrompt(t(key));
        else
            emit toast(t(key));
    });
    connect(player, &Player::webPromptNeeded, this, [this](const QUrl &url) {
        if (url.host() == QLatin1String("accounts.google.com")) // Google refuses to sign in inside an app
            emit signInPrompt(t(QStringLiteral("Your session expired. Sign in again.")));
        else
            m_session->openWebPrompt(url);
    });
    connect(session, &Session::signInCollecting, this, &App::signInCollecting);
    connect(session, &Session::signInFinished, this, [this](bool signedIn) {
        emit signInEnded();
        emit showWindow();
        if (!signedIn)
            emit toast(t(QStringLiteral("You are not signed in. Finish signing in before you close the browser window.")));
    });
    connect(session, &Session::promptFinished, player, &Player::play);
}

App *App::create(QQmlEngine *, QJSEngine *engine)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    s_instance->m_translator = engine->evaluate(QStringLiteral("(app => (key, a, b) => app.translated(key, a ?? '', b ?? ''))"))
                                   .call({engine->newQObject(s_instance)});
    return s_instance;
}

bool App::isSignedIn() const { return m_session->isSignedIn(); }
QString App::pageId() const { return m_session->pageId(); }
QString App::version() const { return QCoreApplication::applicationVersion(); }
// Wayland gives applications no say in stacking; the window manager's own rule does it there.
bool App::canStayOnTop() const { return QGuiApplication::platformName() != QLatin1String("wayland"); }

// MARK: Language

bool App::loadLanguage()
{
    QString language = m_settings->language;
    if (language.isEmpty())
        language = QLocale::system().uiLanguages().value(0).startsWith(QLatin1String("uk")) ? QStringLiteral("uk") : QStringLiteral("en");
    if (language == m_language)
        return false;
    m_language = language;
    m_api->setLanguage(language);
    m_strings.clear();
    if (QFile file(QStringLiteral(":/i18n/%1.json").arg(language)); language != QLatin1String("en") && file.open(QIODevice::ReadOnly)) {
        const QJsonObject strings = QJsonDocument::fromJson(file.readAll()).object();
        for (auto it = strings.begin(); it != strings.end(); ++it)
            m_strings.insert(it.key(), it.value().toString());
    }
    return true;
}

QString App::t(const QString &key, const QString &a, const QString &b) const
{
    QString text = m_strings.value(key, key);
    // Not arg(): a title may itself contain "%2".
    qsizetype at = text.indexOf(QLatin1String("%2"));
    if (at >= 0)
        text.replace(at, 2, b);
    at = text.indexOf(QLatin1String("%1"));
    if (at >= 0)
        text.replace(at, 2, a);
    return text;
}

bool App::hasTray() const { return QSystemTrayIcon::isSystemTrayAvailable(); }

// MARK: Links and routes

QString App::art(const QString &url, int radius) const
{
    return url.isEmpty() ? QString() : QStringLiteral("image://art/%1/%2").arg(radius).arg(QString::fromLatin1(QUrl::toPercentEncoding(url)));
}

QVariantMap App::route(const QString &id, const QString &params) const
{
    if (id == QLatin1String("FEmusic_home"))
        return pageRoute("home");
    if (id == QLatin1String("FEmusic_explore"))
        return pageRoute("explore");
    if (id == QLatin1String("FEmusic_charts"))
        return pageRoute("charts");
    if (id == QLatin1String("FEmusic_history"))
        return pageRoute("history");
    if (id == QLatin1String("VLSE") || id == QLatin1String("FEmusic_library_non_music_audio_list"))
        return pageRoute("podcasts");
    if (id.startsWith(QLatin1String("VL")))
        return pageRoute("playlist", id);
    if (id.startsWith(QLatin1String("MPSP")))
        return pageRoute("podcast", id);
    if (id.startsWith(QLatin1String("MPREb")))
        return pageRoute("album", id, params);
    // "Show all" of an artist carries params and is a browse page.
    if (id.startsWith(QLatin1String("UC")) && params.isEmpty())
        return pageRoute("artist", id);
    return pageRoute("browse", id, params);
}

// Links come from outside, so anything that is not a known path or fails an id check is ignored.
void App::openLink(const QString &raw)
{
    static const QRegularExpression idPattern(QStringLiteral("^[A-Za-z0-9_-]{2,128}$"));
    const auto valid = [](const QString &id) { return idPattern.match(id).hasMatch(); };
    const QUrl url(raw, QUrl::StrictMode);
    QStringList path = url.path().split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (url.scheme() == QLatin1String("rutawave")) {
        // Hosts are lowercased by QUrl, which is fine: only fixed words come first.
        if (!url.host().isEmpty())
            path.prepend(url.host());
    } else if (url.scheme() != QLatin1String("https") || url.host() != QLatin1String("music.youtube.com")) {
        return;
    }
    emit showWindow();
    const QUrlQuery query(url);
    const auto value = [&query](const char *key) { return query.queryItemValue(QString::fromLatin1(key), QUrl::FullyDecoded); };
    const QString head = path.value(0);
    const QString id = path.value(1);
    if (head == QLatin1String("watch")) {
        const QString video = value("v"), list = value("list");
        if (valid(video) && (list.isEmpty() || valid(list)))
            m_player->playTarget({{QStringLiteral("videoId"), video}, {QStringLiteral("playlistId"), list}});
    } else if (head == QLatin1String("playlist") && valid(value("list"))) {
        const QString list = value("list");
        if (list.startsWith(QLatin1String("RD")))
            m_player->playTarget({{QStringLiteral("playlistId"), list}});
        else
            emit navigate(route(QStringLiteral("VL") + list));
    } else if (head == QLatin1String("search")) {
        // '+' means a space here, but an encoded one ("C%2B%2B") is a plus.
        const QString text = QUrl::fromPercentEncoding(query.queryItemValue(QStringLiteral("q"), QUrl::FullyEncoded).replace(QLatin1Char('+'), QLatin1String("%20")).toUtf8()).simplified().left(200);
        if (!text.isEmpty())
            emit navigate({{QStringLiteral("page"), QStringLiteral("search")}, {QStringLiteral("query"), text}});
    } else if ((head == QLatin1String("browse") || head == QLatin1String("channel")) && valid(id)) {
        emit navigate(route(id));
    } else if (head == QLatin1String("podcast") && id.startsWith(QLatin1String("PL")) && valid(id)) {
        emit navigate(route(QStringLiteral("MPSP") + id));
    } else if (head == QLatin1String("explore") || head == QLatin1String("library") || head == QLatin1String("history") || head == QLatin1String("charts")) {
        emit navigate({{QStringLiteral("page"), head}});
    }
}

void App::copyLink(const QVariantMap &item)
{
    const QString base = QStringLiteral("https://music.youtube.com/");
    const QString video = item.value(QStringLiteral("videoId")).toString();
    const QString id = item.value(QStringLiteral("browseId")).toString();
    QString link;
    if (!video.isEmpty())
        link = base + QStringLiteral("watch?v=") + video;
    else if (id.startsWith(QLatin1String("VL")))
        link = base + QStringLiteral("playlist?list=") + id.mid(2);
    else if (id.startsWith(QLatin1String("UC")))
        link = base + QStringLiteral("channel/") + id;
    else if (!id.isEmpty())
        link = base + QStringLiteral("browse/") + id;
    if (link.isEmpty())
        return;
    QGuiApplication::clipboard()->setText(link);
    emit toast(t(QStringLiteral("Link copied")));
}

// MARK: Account

void App::signIn()
{
    if (m_session->openSignIn())
        emit signInStarted();
    else
        emit toast(t(QStringLiteral("To sign in, install Chrome, Chromium, Brave, Edge or Vivaldi.")));
}
void App::cancelSignIn() { m_session->cancelSignIn(); }
void App::signOut() { m_session->signOut(); }
void App::selectChannel(const QString &pageId) { m_session->setPageId(pageId); }

bool App::requireAccount(const QString &reason)
{
    if (isSignedIn())
        return true;
    emit signInPrompt(t(reason));
    return false;
}

void App::loadAccount()
{
    m_account.clear();
    m_channels.clear();
    emit accountChanged();
    if (!isSignedIn())
        return;
    const QString pageId = m_session->pageId();
    m_api->read(QStringLiteral("account"), {}, this, [this, pageId](const QVariantMap &data, const QString &) {
        if (pageId == m_session->pageId() && isSignedIn()) {
            m_account = data;
            emit accountChanged();
        }
    });
    m_api->read(QStringLiteral("channelsOfAccount"), {}, this, [this](const QVariantMap &data, const QString &) {
        if (isSignedIn()) {
            m_channels = data.value(QStringLiteral("items")).toList();
            emit accountChanged();
        }
    });
}

void App::reloadPlaylists()
{
    if (!isSignedIn()) {
        ++m_playlistsRequest;
        m_playlists.clear();
        m_playlistsFailed = false;
        emit playlistsChanged();
        return;
    }
    const int id = ++m_playlistsRequest;
    const auto apply = [this, id](const QVariantMap &data, const QString &error) {
        if (id != m_playlistsRequest) // a newer request, or another account
            return;
        m_playlistsFailed = !error.isEmpty();
        if (error.isEmpty()) {
            m_playlists.clear();
            addPlaylists(id, data, 1);
            return;
        }
        emit playlistsChanged();
    };
    // The library list has covers and owners; the guide is the fallback.
    m_api->read(QStringLiteral("library"), {{QStringLiteral("browseId"), QStringLiteral("FEmusic_liked_playlists")}}, this,
                [this, apply](const QVariantMap &data, const QString &error) {
                    if (error.isEmpty() && !data.value(QStringLiteral("items")).toList().isEmpty())
                        apply(data, error);
                    else
                        m_api->read(QStringLiteral("guide"), {}, this, apply);
                });
}

// The library comes in pages; the sidebar and "Add to playlist" need all of them.
void App::addPlaylists(int id, const QVariantMap &data, int page)
{
    for (const QVariant &item : data.value(QStringLiteral("items")).toList()) {
        const QVariantMap map = item.toMap();
        if (map.value(QStringLiteral("kind")) == QLatin1String("playlist") && map.value(QStringLiteral("browseId")) != QLatin1String("VLSE"))
            m_playlists.append(map);
    }
    emit playlistsChanged();
    const QString more = data.value(QStringLiteral("more")).toString();
    if (more.isEmpty() || page >= 40)
        return;
    m_api->read(QStringLiteral("libraryMore"), {{QStringLiteral("token"), more}}, this, [=, this](const QVariantMap &next, const QString &error) {
        if (id == m_playlistsRequest && error.isEmpty())
            addPlaylists(id, next, page + 1);
    });
}

// MARK: Library edits

void App::write(const QString &endpoint, const QJsonObject &body, const QString &done, const QString &failed, std::function<void(const QVariantMap &)> then,
                std::function<void()> otherwise)
{
    m_api->write(endpoint, body, this, [=, this](const QVariantMap &data, const QString &error) {
        const QString status = data.value(QStringLiteral("status")).toString();
        if (!error.isEmpty() || (!status.isEmpty() && status != QLatin1String("STATUS_SUCCEEDED"))) {
            if (error != QLatin1String("sessionEnded")) // the session reports that itself
                emit toast(t(error == QLatin1String("signInRequired") ? QStringLiteral("Sign in") : failed));
            if (otherwise)
                otherwise();
            return;
        }
        if (!done.isEmpty())
            emit toast(done);
        if (then)
            then(data);
    });
}

static QString ratingEndpoint(const QString &status)
{
    return status == QLatin1String("LIKE") ? QStringLiteral("like/like") : status == QLatin1String("DISLIKE") ? QStringLiteral("like/dislike") : QStringLiteral("like/removelike");
}

void App::rate(const QString &videoId, const QString &status)
{
    if (videoId == m_player->videoId() && m_player->rate(status))
        return;
    if (!requireAccount(QStringLiteral("Sign in to like songs")))
        return;
    write(ratingEndpoint(status), {{QStringLiteral("target"), QJsonObject{{QStringLiteral("videoId"), videoId}}}}, {}, QStringLiteral("Couldn't update the rating"),
          [=, this](const QVariantMap &) { m_player->setRating(videoId, status); });
}

void App::setSaved(const QString &playlistId, bool saved)
{
    if (!requireAccount(QStringLiteral("Sign in to save to your library")))
        return;
    if (playlistId.isEmpty()) {
        emit saveFailed(playlistId, saved);
        return;
    }
    write(ratingEndpoint(saved ? QStringLiteral("LIKE") : QStringLiteral("INDIFFERENT")),
          {{QStringLiteral("target"), QJsonObject{{QStringLiteral("playlistId"), bare(playlistId)}}}},
          t(saved ? QStringLiteral("Saved to library") : QStringLiteral("Removed from library")), QStringLiteral("Couldn't update your library"),
          [=, this](const QVariantMap &) {
              reloadPlaylists();
              emit saveDone(playlistId, saved);
          },
          [=, this] { emit saveFailed(playlistId, saved); });
}

void App::subscribe(const QString &channelId, bool on)
{
    if (!requireAccount(QStringLiteral("Sign in to subscribe")))
        return;
    write(on ? QStringLiteral("subscription/subscribe") : QStringLiteral("subscription/unsubscribe"), {{QStringLiteral("channelIds"), QJsonArray{channelId}}}, {},
          QStringLiteral("Couldn't update the subscription"), [=, this](const QVariantMap &) { emit subscribeDone(channelId); },
          [=, this] { emit subscribeFailed(channelId, on); });
}

void App::createPlaylist(const QString &title, const QString &description, const QString &privacy, const QStringList &videoIds)
{
    QJsonObject body{{QStringLiteral("title"), title.trimmed()}, {QStringLiteral("description"), description}, {QStringLiteral("privacyStatus"), privacy}};
    if (!videoIds.isEmpty())
        body[QStringLiteral("videoIds")] = QJsonArray::fromStringList(videoIds);
    write(QStringLiteral("playlist/create"), body, videoIds.isEmpty() ? QString() : t(QStringLiteral("Added to %1"), title), QStringLiteral("Couldn't create the playlist"),
          [this, open = videoIds.isEmpty()](const QVariantMap &data) {
              reloadPlaylists();
              const QString id = data.value(QStringLiteral("playlistId")).toString();
              if (open && !id.isEmpty())
                  emit navigate(route(QStringLiteral("VL") + id));
          });
}

void App::deletePlaylist(const QString &playlistId)
{
    write(QStringLiteral("playlist/delete"), {{QStringLiteral("playlistId"), bare(playlistId)}}, {}, QStringLiteral("Couldn't update the playlist"), [=, this](const QVariantMap &) {
        reloadPlaylists();
        emit playlistDeleted(QStringLiteral("VL") + bare(playlistId));
    });
}

void App::edit(const QString &playlistId, const QJsonArray &actions, const QString &done, std::function<void()> then)
{
    m_edits.append([=, this] {
        const QString page = QStringLiteral("VL") + bare(playlistId);
        const auto next = [this] {
            m_edits.removeFirst();
            sendNextEdit();
        };
        write(QStringLiteral("browse/edit_playlist"), {{QStringLiteral("playlistId"), bare(playlistId)}, {QStringLiteral("actions"), actions}}, done,
              QStringLiteral("Couldn't update the playlist"),
              [=, this](const QVariantMap &) {
                  emit playlistEdited(page);
                  if (then)
                      then();
                  next();
              },
              [=, this] {
                  emit playlistEditFailed(page);
                  next();
              });
    });
    if (m_edits.size() == 1)
        sendNextEdit();
}

void App::sendNextEdit()
{
    if (m_edits.isEmpty())
        return;
    const auto send = m_edits.first(); // a copy: a refused edit removes itself at once
    send();
}

void App::addToPlaylist(const QString &playlistId, const QStringList &videoIds, const QString &title)
{
    QJsonArray actions;
    for (const QString &id : videoIds)
        actions.append(QJsonObject{{QStringLiteral("action"), QStringLiteral("ACTION_ADD_VIDEO")}, {QStringLiteral("addedVideoId"), id}, {QStringLiteral("dedupeOption"), QStringLiteral("DEDUPE_OPTION_SKIP")}});
    edit(playlistId, actions, t(QStringLiteral("Added to %1"), title));
}

void App::removeFromPlaylist(const QString &playlistId, const QString &videoId, const QString &setVideoId)
{
    edit(playlistId, {QJsonObject{{QStringLiteral("action"), QStringLiteral("ACTION_REMOVE_VIDEO")}, {QStringLiteral("setVideoId"), setVideoId}, {QStringLiteral("removedVideoId"), videoId}}},
         t(QStringLiteral("Removed from the playlist")));
}

void App::moveInPlaylist(const QString &playlistId, const QString &setVideoId, const QString &beforeSetVideoId)
{
    QJsonObject action{{QStringLiteral("action"), QStringLiteral("ACTION_MOVE_VIDEO_BEFORE")}, {QStringLiteral("setVideoId"), setVideoId}};
    if (!beforeSetVideoId.isEmpty())
        action[QStringLiteral("movedSetVideoIdSuccessor")] = beforeSetVideoId;
    edit(playlistId, {action}, {});
}

void App::editPlaylist(const QString &playlistId, const QString &title, const QString &description, const QString &privacy)
{
    QJsonArray actions{QJsonObject{{QStringLiteral("action"), QStringLiteral("ACTION_SET_PLAYLIST_NAME")}, {QStringLiteral("playlistName"), title.trimmed()}},
                       QJsonObject{{QStringLiteral("action"), QStringLiteral("ACTION_SET_PLAYLIST_DESCRIPTION")}, {QStringLiteral("playlistDescription"), description}}};
    if (!privacy.isEmpty())
        actions.append(QJsonObject{{QStringLiteral("action"), QStringLiteral("ACTION_SET_PLAYLIST_PRIVACY")}, {QStringLiteral("playlistPrivacy"), privacy}});
    edit(playlistId, actions, t(QStringLiteral("Playlist updated")), [this] { reloadPlaylists(); });
}

void App::removeFromHistory(const QString &feedbackToken)
{
    write(QStringLiteral("feedback"), {{QStringLiteral("feedbackTokens"), QJsonArray{feedbackToken}}}, t(QStringLiteral("Removed from history")),
          QStringLiteral("Couldn't remove from history"), [this](const QVariantMap &) { emit historyEdited(); });
}

// MARK: Theme

namespace {

const App::Theme kNeutral{QColor(0x31, 0x31, 0x31), QColor(0x42, 0x42, 0x42), QColor(0xff, 0x00, 0x33), {}};

constexpr struct {
    const char *key, *name;
    QRgb base, top, accent;
} kThemes[] = {
    {"graphite", "Graphite", 0x313131, 0x424242, 0xff0033},
    {"black", "Black", 0x0b0b0b, 0x161616, 0xff0033},
    {"midnight", "Midnight", 0x182038, 0x263560, 0x3f7cff},
    {"ocean", "Ocean", 0x122c33, 0x1b4a55, 0x0a9bb0},
    {"forest", "Forest", 0x182b20, 0x264a35, 0x2f9e55},
    {"plum", "Plum", 0x2a1b38, 0x472a60, 0xa24dee},
    {"sunset", "Sunset", 0x38211a, 0x66382a, 0xef6420},
    {"rose", "Rose", 0x381a28, 0x632a45, 0xf03a7d},
};

// Keeps the hue and pulls saturation and brightness into a range that keeps the text readable.
QColor muted(const QColor &color, float darkest, float lightest)
{
    return QColor::fromHsvF(std::max(0.0f, color.hsvHueF()), std::min(color.hsvSaturationF(), 0.45f), std::clamp(color.valueF(), darkest, lightest));
}
// Of WCAG: from 1 to 21.
float luminance(const QColor &color)
{
    const auto linear = [](float part) { return part <= 0.04045f ? part / 12.92f : std::pow((part + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * linear(color.redF()) + 0.7152f * linear(color.greenF()) + 0.0722f * linear(color.blueF());
}
float contrast(const QColor &a, const QColor &b)
{
    const float x = luminance(a) + 0.05f, y = luminance(b) + 0.05f;
    return std::max(x, y) / std::min(x, y);
}
QColor mixed(const QColor &under, const QColor &over, float part)
{
    const auto mix = [part](float a, float b) { return a + (b - a) * part; };
    return QColor::fromRgbF(mix(under.redF(), over.redF()), mix(under.greenF(), over.greenF()), mix(under.blueF(), over.blueF()));
}
QColor average(const QImage &image) { return image.scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).pixelColor(0, 0); }

// The window and accent colours of the desktop. A light desktop gives a dark window of the same hue.
App::Theme systemTheme()
{
    const QPalette palette = QGuiApplication::palette();
    const QColor base = muted(palette.color(QPalette::Window), 0.08f, 0.2f), accent = palette.color(QPalette::Accent);
    // White text lies on the accent as well.
    return {base, base.lighter(135), QColor::fromHslF(std::max(0.0f, accent.hslHueF()), accent.hslSaturationF(), std::min(accent.lightnessF(), 0.58f)), {}};
}

QVariantMap swatch(const char *key, const QString &name, const App::Theme &theme)
{
    return {{QStringLiteral("key"), QString::fromLatin1(key)}, {QStringLiteral("name"), name}, {QStringLiteral("base"), theme.base},
            {QStringLiteral("top"), theme.top}, {QStringLiteral("accent"), theme.accent}};
}

} // namespace

QVariantList App::themes() const
{
    QVariantList out{swatch("", t(QStringLiteral("Default")), {QColor(0x24, 0x3b, 0x55), QColor(0x7a, 0x3b, 0x5e), kNeutral.accent, {}}),
                     swatch("system", t(QStringLiteral("System")), systemTheme())};
    for (const auto &theme : kThemes)
        out.append(swatch(theme.key, t(QString::fromLatin1(theme.name)), {QColor(theme.base), QColor(theme.top), QColor(theme.accent), {}}));
    return out;
}

bool App::hasWidget() const { return qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(QLatin1Char(':')).contains(QLatin1String("KDE")); }

void App::restartPlasma()
{
    auto *process = new QProcess(this);
    const auto failed = [this, process] {
        process->deleteLater();
        emit toast(t(QStringLiteral("Couldn't restart Plasma. Log in to the system again instead.")));
    };
    connect(process, &QProcess::errorOccurred, this, [failed](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            failed();
    });
    connect(process, &QProcess::finished, this, [process, failed](int code) { code == 0 ? process->deleteLater() : failed(); });
    // try-restart: a Plasma that systemd did not start must not get a second one beside it.
    process->start(QStringLiteral("systemctl"), {QStringLiteral("--user"), QStringLiteral("try-restart"), QStringLiteral("plasma-plasmashell.service")});
}

bool App::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() == QEvent::ApplicationPaletteChange && object == qApp) {
        emit themesChanged();
        if (m_settings->theme == QLatin1String("system"))
            setTheme(systemTheme());
    }
    return QObject::eventFilter(object, event);
}

void App::setTheme(const Theme &theme)
{
    if (theme == m_theme)
        return;
    m_theme = theme;
    emit themeChanged();
}

// The default theme takes the colour of the cover; the others do not depend on the song.
void App::updateTheme()
{
    const QString name = m_settings->theme;
    const bool custom = name == QLatin1String("custom"), pictured = custom && m_settings->themeShowsImage && !m_settings->themeImage.isEmpty();
    const QString source = custom ? QStringList{pictured ? m_settings->themeImage : m_settings->themeBase, m_settings->themeAccent, m_settings->themeText,
                                                pictured ? QString::number(m_settings->themeShade) : QString()}.join(QLatin1Char('|'))
                         : name.isEmpty() ? m_player->artwork() : QString();
    if (m_themeKnown && name == m_themeName && source == m_themeSource) // something else changed
        return;
    const bool switched = !m_themeKnown || name != m_themeName;
    m_themeKnown = true;
    m_themeName = name;
    m_themeSource = source;

    if (name.isEmpty()) {
        if (switched || source.isEmpty())
            setTheme(kNeutral); // until the cover arrives
        if (!source.isEmpty())
            loadCoverColor(source);
        return;
    }
    if (name == QLatin1String("system"))
        return setTheme(systemTheme());
    if (custom)
        return setTheme(customTheme());
    for (const auto &theme : kThemes) {
        if (name == QLatin1String(theme.key))
            return setTheme({QColor(theme.base), QColor(theme.top), QColor(theme.accent), {}});
    }
    setTheme(kNeutral);
}

// The user's accent over their colour or picture. Everything else has to stay readable on what they choose.
App::Theme App::customTheme()
{
    Theme out;
    if (const QString picture = m_settings->themeImage; m_settings->themeShowsImage && !picture.isEmpty()) {
        if (picture != m_picture) {
            QImageReader reader(picture);
            reader.setScaledSize({32, 32});
            const QImage image = reader.read();
            m_picture = picture;
            m_pictureColor = image.isNull() ? QColor() : average(image);
        }
        if (m_pictureColor.isValid())
            out.image = QUrl::fromLocalFile(picture).toString();
    }
    const auto dark = [this](const QColor &behind) { // is dark text the one for it?
        return m_settings->themeText.isEmpty() ? luminance(behind) > 0.25f : m_settings->themeText == QLatin1String("dark");
    };
    QColor behind; // the text, on average
    if (out.image.isEmpty()) {
        const QColor chosen(m_settings->themeBase);
        out.base = behind = chosen.isValid() ? chosen : kNeutral.base;
        out.light = dark(behind);
    } else {
        const QColor night = muted(m_pictureColor, 0.14f, 0.22f);
        const QColor day = QColor::fromHsvF(night.hsvHueF() < 0 ? 0 : night.hsvHueF(), std::min(night.hsvSaturationF(), 0.1f), 0.95f);
        const float strength = std::min(std::abs(m_settings->themeShade), 100) / 100.0f;
        out.veil = m_settings->themeShade < 0 ? night : day;
        behind = mixed(m_pictureColor, out.veil, strength);
        out.veil.setAlphaF(strength);
        out.light = dark(behind);
        out.base = out.light ? day : night; // menus and the player bar
    }
    out.top = out.light ? out.base.darker(106) : out.base.lighter(135);
    // An accent like the background would hide the sliders and the switches.
    const QColor chosen(m_settings->themeAccent);
    out.accent = chosen.isValid() ? chosen : kNeutral.accent;
    const QColor wanted = out.accent;
    for (int step = 1; step <= 10 && std::min(contrast(out.accent, out.base), contrast(out.accent, behind)) < 1.5f; ++step)
        out.accent = mixed(wanted, out.light ? Qt::black : Qt::white, step / 10.0f);
    return out;
}

void App::loadCoverColor(const QString &artwork)
{
    QNetworkRequest request{QUrl(ArtProvider::sized(artwork, 60))};
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
    QNetworkReply *reply = ArtProvider::network()->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, artwork] {
        reply->deleteLater();
        const QImage image = QImage::fromData(reply->readAll());
        if (!m_themeName.isEmpty() || artwork != m_themeSource)
            return;
        if (image.isNull()) // offline: not the previous song's colour
            return setTheme(kNeutral);
        const QColor base = muted(average(image), 0.18f, 0.28f);
        setTheme({base, base.lighter(135), kNeutral.accent, {}});
    });
}

bool App::setThemeImage(const QString &path)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);
    reader.setDecideFormatFromContent(true);
    // Larger than a window gains nothing and costs memory for as long as the app runs.
    constexpr QSize most(1920, 1200);
    if (const QSize size = reader.size(); size.width() > most.width() || size.height() > most.height())
        reader.setScaledSize(size.scaled(most, Qt::KeepAspectRatio));
    QImage image = reader.read();
    if (image.isNull())
        return false;
    if (image.hasAlphaChannel()) { // a JPEG has none
        QImage opaque(image.size(), QImage::Format_RGB32);
        opaque.fill(Qt::black);
        QPainter(&opaque).drawImage(0, 0, image);
        image = opaque;
    }
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    // A new name each time: the interface and the widget keep pictures by address.
    const QString copy = folder + QStringLiteral("/theme-%1.jpg").arg(QDateTime::currentMSecsSinceEpoch());
    if (!QDir().mkpath(folder) || !image.save(copy, "JPEG", 90)) {
        QFile::remove(copy);
        return false;
    }
    const QString old = m_settings->themeImage;
    m_settings->themeImage = copy;
    m_settings->themeShowsImage = true;
    m_settings->theme = QStringLiteral("custom");
    emit m_settings->changed();
    if (old != copy && old.startsWith(folder + QStringLiteral("/theme-")))
        QFile::remove(old);
    return true;
}

void App::chooseThemeImage()
{
    auto *dialog = new QFileDialog(nullptr, t(QStringLiteral("Choose a picture")), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    QStringList patterns;
    for (const QByteArray &format : QImageReader::supportedImageFormats())
        patterns.append(QStringLiteral("*.") + QString::fromLatin1(format));
    dialog->setNameFilter(t(QStringLiteral("Pictures")) + QStringLiteral(" (") + patterns.join(QLatin1Char(' ')) + QLatin1Char(')'));
    connect(dialog, &QFileDialog::fileSelected, this, [this](const QString &path) {
        if (!setThemeImage(path))
            emit toast(t(QStringLiteral("Couldn't open this picture")));
    });
    dialog->winId(); // makes the window that belongs above ours
    if (dialog->windowHandle())
        dialog->windowHandle()->setTransientParent(QGuiApplication::focusWindow());
    dialog->open();
}

// MARK: Launch at login

bool App::launchAtLogin() const
{
#ifdef Q_OS_WIN
    return QSettings(kRunKey, QSettings::NativeFormat).contains(QStringLiteral("RutaWave"));
#else
    return QFile::exists(autostartFile());
#endif
}

void App::setLaunchAtLogin(bool on)
{
#ifdef Q_OS_WIN
    QSettings run(kRunKey, QSettings::NativeFormat);
    if (on)
        run.setValue(QStringLiteral("RutaWave"), QLatin1Char('"') + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()) + QStringLiteral("\" --hidden"));
    else
        run.remove(QStringLiteral("RutaWave"));
#else
    const QString path = autostartFile();
    if (on) {
        QDir().mkpath(QFileInfo(path).path());
        QFile file(path);
        if (file.open(QIODevice::WriteOnly))
            file.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=RutaWave\nIcon=rutawave\nExec=\"%1\" --hidden\n").arg(QCoreApplication::applicationFilePath()).toUtf8());
        else
            emit toast(t(QStringLiteral("Couldn't change the login item")));
    } else {
        QFile::remove(path);
    }
#endif
    emit launchAtLoginChanged();
}
