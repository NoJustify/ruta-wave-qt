#include "mediacontrols.h"
#include "player.h"

#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>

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

class MprisControls : public MediaControls {
    Q_OBJECT
public:
    MprisControls(Player *player, QObject *parent)
        : MediaControls(parent)
    {
        new MprisRoot(this);
        new MprisPlayer(player, this);
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.registerObject(kPath, this) || !bus.registerService(QStringLiteral("org.mpris.MediaPlayer2.rutawave")))
            qWarning("MPRIS is not available, media keys will not work");
    }
};

MediaControls *MediaControls::create(Player *player, QWindow *, QObject *parent) { return new MprisControls(player, parent); }

#include "mediacontrols_mpris.moc"
