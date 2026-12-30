#pragma once
#include <QColor>
#include <QHash>
#include <QJSValue>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <functional>

class InnerTube;
class QJSEngine;
class QQmlEngine;
class Player;
class Session;
class Settings;

// The QML-facing side of everything that is not playback: account, library edits, settings, links, theme.
class App : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool signedIn READ isSignedIn NOTIFY signedInChanged)
    Q_PROPERTY(QVariantMap account READ account NOTIFY accountChanged)
    Q_PROPERTY(QVariantList channels READ channels NOTIFY accountChanged)
    Q_PROPERTY(QJSValue t READ translator NOTIFY languageChanged)
    Q_PROPERTY(QString pageId READ pageId NOTIFY accountChanged)
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY playlistsChanged)
    Q_PROPERTY(bool playlistsFailed READ playlistsFailed NOTIFY playlistsChanged)
    Q_PROPERTY(QColor themeBase READ themeBase NOTIFY themeChanged)
    Q_PROPERTY(QColor themeTop READ themeTop NOTIFY themeChanged)
    Q_PROPERTY(QColor themeAccent READ themeAccent NOTIFY themeChanged)
    Q_PROPERTY(QColor themeVeil READ themeVeil NOTIFY themeChanged)
    Q_PROPERTY(bool themeLight READ themeLight NOTIFY themeChanged)
    Q_PROPERTY(QString themeImage READ themeImage NOTIFY themeChanged)
    Q_PROPERTY(QVariantList themes READ themes NOTIFY themesChanged)
    Q_PROPERTY(bool hasWidget READ hasWidget CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool canStayOnTop READ canStayOnTop CONSTANT)
    Q_PROPERTY(bool launchAtLogin READ launchAtLogin WRITE setLaunchAtLogin NOTIFY launchAtLoginChanged)
public:
    struct Theme {
        QColor base, top, accent;
        QString image = {};
        QColor veil = {}; // over the picture, with its opacity
        bool light = false; // a light window with dark text
        bool operator==(const Theme &) const = default;
    };

    App(Settings *settings, Session *session, InnerTube *api, Player *player, QObject *parent = nullptr);

    static App *create(QQmlEngine *, QJSEngine *); // the one main() made

    Settings *settings() const { return m_settings; }
    bool isSignedIn() const;
    QVariantMap account() const { return m_account; }
    QVariantList channels() const { return m_channels; }
    QString pageId() const;
    QVariantList playlists() const { return m_playlists; }
    bool playlistsFailed() const { return m_playlistsFailed; }
    QColor themeBase() const { return m_theme.base; }
    QColor themeTop() const { return m_theme.top; }
    QColor themeAccent() const { return m_theme.accent; }
    QString themeImage() const { return m_theme.image; } // file URL of the picture behind the window, or empty
    QColor themeVeil() const { return m_theme.veil; }
    bool themeLight() const { return m_theme.light; }
    QVariantList themes() const; // { key, name, base, top, accent }
    bool hasWidget() const; // the desktop is Plasma
    // The user's picture becomes the background of the custom theme. The app keeps a copy; false when the file is not a picture.
    bool setThemeImage(const QString &path);
    Q_INVOKABLE void chooseThemeImage();
    Q_INVOKABLE void restartPlasma(); // the panel and desktop only; it is how Plasma takes a new version of the widget
    Q_INVOKABLE QUrl pictureUrl(const QString &path) const { return QUrl::fromLocalFile(path); }
    QString version() const;
    bool canStayOnTop() const;
    bool launchAtLogin() const;
    void setLaunchAtLogin(bool on);

    // English is the key; %1 and %2 are replaced.
    // QML calls App.t() just the same, but there it is a property that holds a function: a binding that calls it
    // thereby reads the property, and is evaluated again when the language changes.
    QString t(const QString &key, const QString &a = {}, const QString &b = {}) const;
    Q_INVOKABLE QString translated(const QString &key, const QString &a, const QString &b) const { return t(key, a, b); }
    QJSValue translator() const { return m_translator; }
    Q_INVOKABLE QString art(const QString &url, int radius) const; // image://art source
    Q_INVOKABLE QVariantMap route(const QString &browseId, const QString &params = {}) const;
    Q_INVOKABLE void openLink(const QString &url);
    Q_INVOKABLE void copyLink(const QVariantMap &item);
    Q_INVOKABLE bool hasTray() const; // the desktop shows tray icons now

    Q_INVOKABLE void signIn();
    Q_INVOKABLE void cancelSignIn();
    Q_INVOKABLE void signOut();
    Q_INVOKABLE void selectChannel(const QString &pageId);
    // False, with a message, for a guest.
    Q_INVOKABLE bool requireAccount(const QString &reason);

    Q_INVOKABLE void rate(const QString &videoId, const QString &status);
    Q_INVOKABLE void setSaved(const QString &playlistId, bool saved);
    Q_INVOKABLE void subscribe(const QString &channelId, bool on);
    Q_INVOKABLE void createPlaylist(const QString &title, const QString &description, const QString &privacy, const QStringList &videoIds);
    Q_INVOKABLE void deletePlaylist(const QString &playlistId);
    Q_INVOKABLE void addToPlaylist(const QString &playlistId, const QStringList &videoIds, const QString &title);
    Q_INVOKABLE void removeFromPlaylist(const QString &playlistId, const QString &videoId, const QString &setVideoId);
    // Puts the row before `beforeSetVideoId`, or last when that is empty.
    Q_INVOKABLE void moveInPlaylist(const QString &playlistId, const QString &setVideoId, const QString &beforeSetVideoId);
    Q_INVOKABLE void editPlaylist(const QString &playlistId, const QString &title, const QString &description, const QString &privacy);
    Q_INVOKABLE void removeFromHistory(const QString &feedbackToken);
    Q_INVOKABLE void reloadPlaylists();

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

signals:
    void ready(); // the session is restored, requests may start
    void identityChanged();
    void signedInChanged();
    void accountChanged();
    void playlistsChanged();
    void themeChanged();
    void languageChanged();
    void themesChanged(); // the system's colours are other ones
    void launchAtLoginChanged();
    void toast(const QString &text);
    void signInPrompt(const QString &reason);
    void signInStarted();
    void signInCollecting(); // the browser window is done with
    void signInEnded();
    void navigate(const QVariantMap &route);
    void showWindow();
    void playlistEdited(const QString &playlistId);
    void playlistEditFailed(const QString &playlistId);
    void playlistDeleted(const QString &playlistId);
    void historyEdited();
    void saveDone(const QString &playlistId, bool saved);
    void saveFailed(const QString &playlistId, bool wanted);
    void subscribeDone(const QString &channelId);
    void subscribeFailed(const QString &channelId, bool wanted);

private:
    static inline App *s_instance = nullptr;
    void write(const QString &endpoint, const QJsonObject &body, const QString &done, const QString &failed, std::function<void(const QVariantMap &)> then = {},
               std::function<void()> otherwise = {});
    void edit(const QString &playlistId, const QJsonArray &actions, const QString &done, std::function<void()> then = {});
    void sendNextEdit();
    bool loadLanguage(); // false when it is the same one
    void loadAccount();
    void updateTheme();
    void setTheme(const Theme &theme);
    Theme customTheme();
    void loadCoverColor(const QString &artwork);

    Settings *m_settings;
    Session *m_session;
    InnerTube *m_api;
    Player *m_player;
    QHash<QString, QString> m_strings;
    QJSValue m_translator;
    QString m_language;
    QVariantMap m_account;
    QVariantList m_channels;
    QVariantList m_playlists;
    bool m_playlistsFailed = false;
    int m_playlistsRequest = 0;
    void addPlaylists(int id, const QVariantMap &data, int page);
    QList<std::function<void()>> m_edits; // playlist edits go out one by one, in order
    Theme m_theme;
    QString m_themeName; // what the theme was last made from
    QString m_themeSource;
    bool m_themeKnown = false;
    QString m_picture; // the one m_pictureColor is the average of
    QColor m_pictureColor;
};
