#pragma once
#include <QElapsedTimer>
#include <QHash>
#include <QJsonArray>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class InnerTube;
class QJSEngine;
class QQmlEngine;
class Session;
class QWebEnginePage;
class PlayerPage;
class Player;

// The only object the page can reach.
class PageBridge : public QObject {
    Q_OBJECT
public:
    explicit PageBridge(Player *player, QObject *parent);
    Q_INVOKABLE void postMessage(const QString &document, const QString &message);

private:
    Player *m_player;
};

// Drives the site's own player in a hidden web page. Commands go in through `window.__bridge`,
// events come back over a QWebChannel. Also keeps the user's volume, repeat and shuffle across page
// loads, resumes the last track and recovers from crashes and stalled loads.
//
// The page is by far the heaviest part of the app, so it exists only while there is something to play. At
// launch, and after a long pause, the player is "parked": the song is known, `m_resumeAt` holds the position
// and the first command that needs the page loads it.
class Player : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString videoId READ videoId NOTIFY songChanged)
    Q_PROPERTY(QString title READ title NOTIFY songChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY songChanged)
    Q_PROPERTY(QString artwork READ artwork NOTIFY songChanged)
    Q_PROPERTY(double duration READ duration NOTIFY songChanged)
    Q_PROPERTY(bool hasSong READ hasSong NOTIFY songChanged)
    Q_PROPERTY(QVariantMap details READ details NOTIFY detailsChanged)
    Q_PROPERTY(bool detailsLoading READ areDetailsLoading NOTIFY detailsChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(bool paused READ isPaused NOTIFY stateChanged)
    Q_PROPERTY(bool ad READ isAd NOTIFY stateChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY stateChanged)
    Q_PROPERTY(double volume READ volume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ isMuted NOTIFY volumeChanged)
    Q_PROPERTY(QString repeatMode READ repeatMode NOTIFY modesChanged)
    Q_PROPERTY(bool shuffled READ isShuffled NOTIFY modesChanged)
    Q_PROPERTY(QString like READ like NOTIFY likeChanged)
    Q_PROPERTY(int ratings READ ratings NOTIFY ratingsChanged) // grows with every change; read ratingOf() after it
    Q_PROPERTY(QVariantList queue READ queue NOTIFY queueChanged)
    Q_PROPERTY(bool queueLoading READ isQueueLoading NOTIFY queueChanged) // the rows after the picked song are still to come
    Q_PROPERTY(int queueIndex READ queueIndex NOTIFY queueChanged)
public:
    Player(Session *session, InnerTube *api, QObject *parent = nullptr);
    ~Player() override;
    static Player *create(QQmlEngine *, QJSEngine *); // the one main() made

    QString videoId() const { return m_song.value(QStringLiteral("videoId")).toString(); }
    QString title() const { return shown(QStringLiteral("title")); }
    QString artist() const { return shown(QStringLiteral("artist")); }
    QString artwork() const { return shown(QStringLiteral("artwork")); }
    double duration() const { return m_pending.isEmpty() ? m_song.value(QStringLiteral("duration")).toDouble() : 0; }
    bool isPending() const { return !m_pending.isEmpty(); } // picked, not confirmed by the page yet
    bool hasSong() const { return !m_song.isEmpty() || !m_pending.isEmpty(); }
    QVariantMap details() const { return m_pending.isEmpty() ? m_details : QVariantMap(); } // not those of the song before
    bool areDetailsLoading() const { return m_detailsLoading; }
    double position() const { return m_pending.isEmpty() ? m_elapsed : 0; }
    bool isPaused() const { return m_paused; }
    bool isReady() const { return m_ready; }
    bool isAd() const { return m_ad; }
    bool isLoading() const { return m_starting || (m_buffering && !m_paused); }
    double volume() const { return m_volume; }
    bool isMuted() const { return m_muted; }
    QString repeatMode() const { return m_repeat; }
    bool isShuffled() const { return m_shuffled; }
    QString like() const { return m_like; }
    bool canRate() const; // the current song can be liked now
    int ratings() const { return m_ratingsVersion; }
    QVariantList queue() const { return m_queue; }
    bool isQueueLoading() const { return m_queueWait.isActive(); }
    int queueIndex() const;

    void resumeLast();
    void savePosition();

public slots:
    // `item` is a parsed catalogue item, or a bare watch target { videoId, playlistId, params }.
    void playItem(const QVariantMap &item);
    void playTarget(const QVariantMap &target, const QVariantMap &preview = {}, bool shuffle = false);
    void startRadio(const QVariantMap &item);
    void enqueueItem(const QVariantMap &item, bool playNext);

    void play();
    void pause();
    void togglePlay();
    void next();
    void previous();
    void seek(double seconds);
    void seekBy(double delta);
    void setVolume(double level);
    void toggleMute();
    void cycleRepeat();
    void setRepeatMode(const QString &mode); // NONE, ALL or ONE
    void toggleShuffle();
    bool rate(const QString &status); // LIKE, DISLIKE or INDIFFERENT; false: nothing to rate right now
    QString ratingOf(const QString &videoId) const { return m_ratings.value(videoId); } // empty: not known
    void setRating(const QString &videoId, const QString &status); // the user's own change, for every place that shows it
    void jump(int index);
    void removeFromQueue(int index);
    void moveInQueue(int from, int to);

signals:
    void songChanged();
    void trackStarted(); // a new track was committed by the page
    void detailsChanged();
    void positionChanged();
    void seeked();
    void stateChanged();
    void volumeChanged();
    void modesChanged();
    void likeChanged();
    void queueChanged();
    void notice(const QString &text); // untranslated key
    void ratingsChanged();
    void songRated(const QString &videoId, const QString &status); // by the user, or taken back after a failure
    void webPromptNeeded(const QUrl &url);

private:
    static inline Player *s_instance = nullptr;
    friend class PlayerPage;
    friend class PageBridge;
    void postMessage(const QString &document, const QString &message);
    QString shown(const QString &key) const { return (m_pending.isEmpty() ? m_song : m_pending).value(key).toString(); }
    void reset();
    void ensurePage();
    void load(const QString &videoId, const QString &playlistId, double resumeAt = -1);
    void navigate();
    void destroyPage();
    void park();
    void runWhenUp(const QString &action, const QJsonArray &args = {});
    void syncRepeat();
    void setLike(const QString &status);
    bool learnRating(const QString &videoId, const QString &status);
    void loadLikes(const QString &more = {}, int page = 0);
    void reload();
    void snapshotForRestore();
    void crashed();
    void revive();
    void run(const QString &action, const QJsonArray &args = {});
    bool command(const QString &action, const QJsonArray &args = {});
    QJsonArray row(int index) const;
    void handleSong(const QJsonObject &message);
    void setPending(const QVariantMap &item);
    void setStarting(bool starting);
    void fetchDetails();
    void showQueue(const QVariantList &items);
    void expectQueue(const QString &videoId, const QString &playlistId, const QVariantMap &item);
    void returnToSong();
    void failStart(const QString &text);

    Session *m_session;
    InnerTube *m_api;
    QSettings m_settings;
    PlayerPage *m_page = nullptr;

    QVariantMap m_song;    // what the page plays
    QVariantMap m_pending; // what the user picked and the page has not confirmed yet
    QVariantMap m_details; // up-next metadata for the song
    QVariantList m_queue;
    int m_queueOffset = 0;
    std::pair<QVariantList, int> m_queueBefore; // for the song that comes back when a pick fails
    bool m_pickFailed = false; // the picked song is unavailable, and the page may still go on to the next
    QTimer m_queueWait; // runs until the page has filled the queue of a pick
    bool m_queueEdited = false; // differs from what the playlist alone would give
    bool m_detailsLoading = false;
    double m_elapsed = 0;
    double m_volume = 1;
    bool m_muted = false;
    bool m_paused = true;
    bool m_ready = false;
    bool m_ad = false;
    bool m_buffering = false;
    bool m_starting = false;
    bool m_shuffled = false;
    QString m_repeat = QStringLiteral("NONE");
    QString m_like = QStringLiteral("INDIFFERENT");
    QHash<QString, QString> m_ratings; // by video id, as far as known
    QSet<QString> m_ownRatings; // changed here; an answer already on its way may be older
    int m_ratingsVersion = 0;
    bool m_likesAsked = false;

    // The load under way
    QString m_targetVideo;
    QString m_targetList;
    QString m_songList; // the list the confirmed song belongs to
    QString m_document;      // the page document that sends events now
    QString m_staleDocument; // the one being replaced; its last events are dropped
    double m_resumeAt = -1;
    QStringList m_restoreQueue;
    QList<std::pair<QString, QJsonArray>> m_whenUp; // commands given while the page was not up
    bool m_resolving = false;    // a playlist's first track is being looked up
    bool m_resolvePaused = false; // and the user pressed pause meanwhile
    bool m_holdPause = false; // the track must stay paused once it is up
    bool m_wantsPlay = false;
    QString m_pageRepeat; // the page's own mode, brought in line with m_repeat
    int m_repeatTries = 0;
    QTimer m_repeatSync;
    QTimer m_playCheck; // play was sent to the page and must show
    bool m_syncShuffle = false;
    bool m_shuffleOnce = false;
    int m_attempts = 0;
    int m_requestId = 0; // the newest play request wins
    int newRequest();
    bool canEditQueue();
    int m_superseded = 0; // loads cut short by a newer one; each still reports a failure
    bool m_loading = false;
    bool m_adHeld = false; // the load watchdog waits for an ad to end
    int m_unavailable = 0;
    QTimer m_watchdog;
    QTimer m_skip;
    QTimer m_stall;
    QTimer m_idle;
    QElapsedTimer m_playedFor;
    double m_savedPosition = -1;
};
