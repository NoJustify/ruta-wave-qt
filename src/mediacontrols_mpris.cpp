#include "mediacontrols.h"
#include "apirequest.h"
#include "app.h"
#include "player.h"
#include "settings.h"

#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace {
const QString kPath = QStringLiteral("/org/mpris/MediaPlayer2");
qlonglong micro(double seconds) { return qlonglong(seconds * 1000000); }
} // namespace

class MprisRoot : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes CONSTANT)
    Q_PROPERTY(bool CanRaise READ yes CONSTANT)
    Q_PROPERTY(bool HasTrackList READ no CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ none CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ none CONSTANT)
public:
    explicit MprisRoot(MediaControls *parent)
        : QDBusAbstractAdaptor(parent)
        , m_controls(parent)
    {
    }
    bool yes() const { return true; }
    bool no() const { return false; }
    QString identity() const { return QStringLiteral("RutaWave"); }
    QString desktopEntry() const { return QStringLiteral("rutawave"); }
    QStringList none() const { return {}; }

public slots:
    void Raise() { emit m_controls->raiseRequested(); }
    void Quit() { emit m_controls->quitRequested(); }

private:
    MediaControls *m_controls;
};

class MprisPlayer : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(QString LoopStatus READ loop WRITE setLoop)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(double MinimumRate READ rate)
    Q_PROPERTY(double MaximumRate READ rate)
    Q_PROPERTY(bool Shuffle READ shuffle WRITE setShuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(bool CanGoNext READ hasSong)
    Q_PROPERTY(bool CanGoPrevious READ hasSong)
    Q_PROPERTY(bool CanPlay READ hasSong)
    Q_PROPERTY(bool CanPause READ hasSong)
    Q_PROPERTY(bool CanSeek READ hasSong)
    Q_PROPERTY(bool CanControl READ yes)
public:
    MprisPlayer(Player *player, QObject *parent)
        : QDBusAbstractAdaptor(parent)
        , m_player(player)
    {
        connect(player, &Player::songChanged, this, [this] { publish({"Metadata", "CanGoNext", "CanGoPrevious", "CanPlay", "CanPause", "CanSeek"}); });
        connect(player, &Player::detailsChanged, this, [this] { publish({"Metadata"}); });
        connect(player, &Player::stateChanged, this, [this] {
            if (const QString now = status(); now != m_lastStatus) {
                m_lastStatus = now;
                publish({"PlaybackStatus"});
            }
        });
        connect(player, &Player::volumeChanged, this, [this] { publish({"Volume"}); });
        connect(player, &Player::modesChanged, this, [this] { publish({"LoopStatus", "Shuffle"}); });
        connect(player, &Player::seeked, this, [this] { emit Seeked(position()); });
    }

    bool yes() const { return true; }
    bool hasSong() const { return m_player->hasSong(); }
    double rate() const { return 1; }
    void setRate(double) { }
    QString status() const { return !m_player->hasSong() ? QStringLiteral("Stopped") : m_player->isPaused() ? QStringLiteral("Paused") : QStringLiteral("Playing"); }
    QString loop() const
    {
        const QString mode = m_player->repeatMode();
        return mode == QLatin1String("ONE") ? QStringLiteral("Track") : mode == QLatin1String("ALL") ? QStringLiteral("Playlist") : QStringLiteral("None");
    }
    void setLoop(const QString &wanted)
    {
        if (wanted == QLatin1String("None") || wanted == QLatin1String("Playlist") || wanted == QLatin1String("Track"))
            m_player->setRepeatMode(wanted == QLatin1String("Track") ? QStringLiteral("ONE") : wanted == QLatin1String("Playlist") ? QStringLiteral("ALL") : QStringLiteral("NONE"));
    }
    bool shuffle() const { return m_player->isShuffled(); }
    void setShuffle(bool on)
    {
        if (on != shuffle())
            m_player->toggleShuffle();
    }
    double volume() const { return m_player->isMuted() ? 0 : m_player->volume(); }
    void setVolume(double level) { m_player->setVolume(level); }
    qlonglong position() const { return micro(m_player->position()); }
    // A video id may hold '-', which an object path may not.
    QDBusObjectPath trackId() const
    {
        // While the next song loads, the title is already its own and the id is still the previous song's.
        const QString id = m_player->isPending() ? QStringLiteral("pending") : m_player->videoId();
        return QDBusObjectPath(QStringLiteral("/rutawave/track/t") + QString::fromLatin1(id.toLatin1().toHex()));
    }
    QVariantMap metadata() const
    {
        if (!m_player->hasSong())
            return {{QStringLiteral("mpris:trackid"), QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack")))}};
        QVariantMap map{{QStringLiteral("mpris:trackid"), QVariant::fromValue(trackId())},
                        {QStringLiteral("xesam:title"), m_player->title()},
                        {QStringLiteral("xesam:artist"), QStringList{m_player->artist()}},
                        {QStringLiteral("mpris:artUrl"), m_player->artwork()}};
        if (!m_player->isPending())
            map[QStringLiteral("xesam:url")] = QStringLiteral("https://music.youtube.com/watch?v=") + m_player->videoId();
        if (m_player->duration() > 0)
            map[QStringLiteral("mpris:length")] = micro(m_player->duration());
        const QString album = m_player->details().value(QStringLiteral("album")).toMap().value(QStringLiteral("name")).toString();
        if (!album.isEmpty())
            map[QStringLiteral("xesam:album")] = album;
        return map;
    }

public slots:
    void Next() { m_player->next(); }
    void Previous() { m_player->previous(); }
    void Pause() { m_player->pause(); }
    void PlayPause() { m_player->togglePlay(); }
    void Stop() { m_player->pause(); }
    void Play() { m_player->play(); }
    void Seek(qlonglong offset)
    {
        // The specification: a seek past the end acts like Next.
        const double to = m_player->position() + double(offset) / 1000000;
        if (m_player->duration() > 0 && to > m_player->duration())
            m_player->next();
        else
            m_player->seek(to);
    }
    void SetPosition(const QDBusObjectPath &track, qlonglong position)
    {
        // A stale track or a place outside it is ignored.
        const double to = double(position) / 1000000;
        if (track == trackId() && to >= 0 && to <= m_player->duration())
            m_player->seek(to);
    }
    void OpenUri(const QString &) { }

signals:
    void Seeked(qlonglong Position);

private:
    void publish(std::initializer_list<const char *> names)
    {
        QVariantMap changed;
        for (const char *name : names)
            changed.insert(QString::fromLatin1(name), property(name));
        QDBusMessage message = QDBusMessage::createSignal(kPath, QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"));
        message << QStringLiteral("org.mpris.MediaPlayer2.Player") << changed << QStringList();
        QDBusConnection::sessionBus().send(message);
    }

    Player *m_player;
    QString m_lastStatus;
};

// What MPRIS has no words for, for the Plasma widget: the queue, the rating of the current song and the search.
class WidgetInterface : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.nojustify.rutawave.Widget")
    Q_PROPERTY(QString Song READ song)
    Q_PROPERTY(QString Queue READ queue)
    Q_PROPERTY(int QueueIndex READ queueIndex)
    Q_PROPERTY(bool QueueLoading READ queueLoading)
    Q_PROPERTY(QString Ratings READ ratings)
    Q_PROPERTY(QString Like READ like)
    Q_PROPERTY(bool CanRate READ canRate)
    Q_PROPERTY(QString Theme READ theme)
    Q_PROPERTY(QString Found READ found)
public:
    WidgetInterface(App *app, Player *player, QObject *parent)
        : QDBusAbstractAdaptor(parent)
        , m_app(app)
        , m_player(player)
    {
        const auto themed = [this] {
            if (const QString now = theme(); now != m_lastTheme) {
                m_lastTheme = now;
                publish({"Theme"});
            }
        };
        m_lastTheme = theme();
        connect(&m_search, &ApiRequest::done, this, [this](const QVariantMap &page) {
            m_query = m_asked;
            m_found.clear();
            QVariantList songs = page.value(QStringLiteral("items")).toList();
            if (const QVariantMap top = page.value(QStringLiteral("top")).toMap(); !top.isEmpty())
                songs.prepend(top);
            for (const QVariant &song : std::as_const(songs)) {
                const QVariantMap item = song.toMap();
                if (m_found.size() < 20 && item.value(QStringLiteral("kind")) == QLatin1String("track") && item.value(QStringLiteral("available"), true).toBool())
                    m_found.append(item);
            }
            publish({"Found"});
        });
        connect(&m_search, &ApiRequest::failed, this, [this] {
            m_query = m_asked;
            m_found.clear();
            publish({"Found"});
        });
        connect(app, &App::themeChanged, this, themed);
        connect(app->settings(), &Settings::changed, this, themed);
        connect(player, &Player::queueChanged, this, [this] { publish({"Queue", "QueueIndex", "QueueLoading", "Ratings"}); });
        connect(player, &Player::ratingsChanged, this, [this] { publish({"Ratings"}); });
        connect(player, &Player::likeChanged, this, [this] { publish({"Like"}); });
        connect(player, &Player::songChanged, this, [this] {
            m_lastCanRate = canRate();
            publish({"Song", "Like", "CanRate"});
        });
        connect(player, &Player::stateChanged, this, [this] {
            if (const bool now = canRate(); now != m_lastCanRate) {
                m_lastCanRate = now;
                publish({"CanRate"});
            }
        });
    }

    // JSON: Plasma's QML does not unpack nested D-Bus maps, MPRIS Metadata among them.
    QString song() const
    {
        if (!m_player->hasSong())
            return QStringLiteral("{}");
        const QJsonObject song{{QStringLiteral("videoId"), m_player->videoId()}, {QStringLiteral("title"), m_player->title()}, {QStringLiteral("artist"), m_player->artist()},
                               {QStringLiteral("artwork"), m_player->artwork()}, {QStringLiteral("length"), m_player->duration()}};
        return QString::fromUtf8(QJsonDocument(song).toJson(QJsonDocument::Compact));
    }
    QString queue() const
    {
        QJsonArray rows;
        for (const QVariant &entry : m_player->queue()) {
            const QVariantMap song = entry.toMap();
            QJsonObject row;
            for (const char *key : {"videoId", "title", "artist", "artwork", "length"})
                row.insert(QString::fromLatin1(key), song.value(QString::fromLatin1(key)).toString());
            rows.append(row);
        }
        return QString::fromUtf8(QJsonDocument(rows).toJson(QJsonDocument::Compact));
    }
    int queueIndex() const { return m_player->queueIndex(); }
    bool queueLoading() const { return m_player->isQueueLoading(); }
    // { videoId: LIKE or DISLIKE } for the songs of the queue. Apart from it, so that a like does not rebuild the list.
    QString ratings() const
    {
        QJsonObject out;
        for (const QVariant &entry : m_player->queue()) {
            const QString id = entry.toMap().value(QStringLiteral("videoId")).toString();
            if (const QString rating = m_player->ratingOf(id); rating == QLatin1String("LIKE") || rating == QLatin1String("DISLIKE"))
                out.insert(id, rating);
        }
        return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
    }
    QString like() const { return m_player->like(); }
    bool canRate() const { return m_player->canRate(); }
    // { base, top, accent, image, veil, light }, or nothing when the widget is to look like the desktop.
    QString theme() const
    {
        const Settings *settings = m_app->settings();
        if (!settings->themeInWidget || settings->theme.isEmpty() || settings->theme == QLatin1String("system"))
            return QStringLiteral("{}");
        const QJsonObject theme{{QStringLiteral("base"), m_app->themeBase().name()}, {QStringLiteral("top"), m_app->themeTop().name()},
                                {QStringLiteral("accent"), m_app->themeAccent().name()}, {QStringLiteral("image"), m_app->themeImage()},
                                {QStringLiteral("veil"), m_app->themeVeil().name(QColor::HexArgb)}, {QStringLiteral("light"), m_app->themeLight()}};
        return QString::fromUtf8(QJsonDocument(theme).toJson(QJsonDocument::Compact));
    }
    // { query, error, songs } of the last finished search. The query tells the widget whether it is the answer it waits for.
    QString found() const
    {
        QJsonArray songs;
        for (const QVariantMap &item : m_found) {
            QStringList artists;
            for (const QVariant &artist : item.value(QStringLiteral("artists")).toList())
                artists.append(artist.toMap().value(QStringLiteral("name")).toString());
            songs.append(QJsonObject{{QStringLiteral("videoId"), item.value(QStringLiteral("videoId")).toString()},
                                     {QStringLiteral("title"), item.value(QStringLiteral("title")).toString()},
                                     {QStringLiteral("artist"), artists.isEmpty() ? item.value(QStringLiteral("subtitle")).toString() : artists.join(QStringLiteral(", "))},
                                     {QStringLiteral("artwork"), item.value(QStringLiteral("thumb")).toString()},
                                     {QStringLiteral("length"), item.value(QStringLiteral("duration")).toString()}});
        }
        const QJsonObject found{{QStringLiteral("query"), m_query}, {QStringLiteral("error"), m_search.error()}, {QStringLiteral("songs"), songs}};
        return QString::fromUtf8(QJsonDocument(found).toJson(QJsonDocument::Compact));
    }

public slots:
    void Search(const QString &query)
    {
        const QString text = query.simplified().left(200);
        if (text.isEmpty())
            return;
        m_asked = text; // the songs found before stay playable until the answer
        // The parameter is the "Songs" filter of the search page.
        m_search.run(QStringLiteral("search"), {{QStringLiteral("query"), text}, {QStringLiteral("params"), QStringLiteral("EgWKAQIIAWoSEAUQCRAQEAMQBBAKEA4QFRAR")}});
    }
    void PlayFound(const QString &videoId)
    {
        for (const QVariantMap &item : std::as_const(m_found)) {
            if (item.value(QStringLiteral("videoId")).toString() == videoId) {
                m_player->playItem(item);
                return;
            }
        }
    }
    // The search page of the window, with albums, artists and the rest.
    void ShowSearch(const QString &query)
    {
        m_app->openLink(QStringLiteral("https://music.youtube.com/search?q=") + QString::fromLatin1(QUrl::toPercentEncoding(query)));
    }
    // The id guards against a queue that changed since the widget read it.
    void Jump(int index, const QString &videoId)
    {
        if (index >= 0 && index < m_player->queue().size() && m_player->queue().at(index).toMap().value(QStringLiteral("videoId")).toString() == videoId)
            m_player->jump(index);
    }
    void SeekTo(double seconds)
    {
        if (seconds >= 0 && seconds <= m_player->duration())
            m_player->seek(seconds);
    }
    void Rate(const QString &status)
    {
        if (status == QLatin1String("LIKE") || status == QLatin1String("DISLIKE") || status == QLatin1String("INDIFFERENT"))
            m_player->rate(status);
    }

private:
    void publish(std::initializer_list<const char *> names)
    {
        QVariantMap changed;
        for (const char *name : names)
            changed.insert(QString::fromLatin1(name), property(name));
        QDBusMessage message = QDBusMessage::createSignal(kPath, QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"));
        message << QStringLiteral("io.github.nojustify.rutawave.Widget") << changed << QStringList();
        QDBusConnection::sessionBus().send(message);
    }

    App *m_app;
    Player *m_player;
    bool m_lastCanRate = false;
    QString m_lastTheme;
    ApiRequest m_search;
    QString m_asked;
    QString m_query; // what m_found answers
    QList<QVariantMap> m_found;
};

class MprisControls : public MediaControls {
    Q_OBJECT
public:
    MprisControls(App *app, Player *player, QObject *parent)
        : MediaControls(parent)
    {
        new MprisRoot(this);
        new MprisPlayer(player, this);
        new WidgetInterface(app, player, this);
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.registerObject(kPath, this) || !bus.registerService(QStringLiteral("org.mpris.MediaPlayer2.rutawave")))
            qWarning("MPRIS is not available, media keys will not work");
    }
};

MediaControls *MediaControls::create(App *app, Player *player, QWindow *, QObject *parent) { return new MprisControls(app, player, parent); }

#include "mediacontrols_mpris.moc"
