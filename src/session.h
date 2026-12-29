#pragma once
#include <QHash>
#include <QNetworkCookie>
#include <QObject>
#include <QPointer>
#include <QTimer>

class BrowserSignIn;
class QWebEnginePage;
class QWebEngineProfile;
class QWidget;

// The web profile of the hidden player and the session cookies, taken from the browser the user signed in with.
// The app never sees the password.
class Session : public QObject {
    Q_OBJECT
public:
    explicit Session(QObject *parent = nullptr);
    ~Session() override;

    QWebEngineProfile *profile() const { return m_profile; }
    bool isReady() const { return m_ready; }
    bool isSignedIn() const { return m_signedIn; }

    QByteArray cookieHeader() const; // live cookies for music.youtube.com
    QByteArray sapisid() const;

    QString pageId() const { return m_pageId; } // brand account, empty for the personal profile
    void setPageId(const QString &pageId);

    // Opens the user's own browser; false if there is none that can hand the session over.
    bool openSignIn();
    void cancelSignIn();
    // The site wants an answer (cookie consent) that only the user can give.
    void openWebPrompt(const QUrl &url);
    void signOut();
    void expire(); // the server refused the session

signals:
    void ready();
    void signedInChanged();
    void identityChanged(); // guest <-> account, or another channel
    void expired();
    void promptFinished();
    void signInCollecting();
    void signInFinished(bool signedIn);

private:
    void adopt(const QList<QNetworkCookie> &cookies);
    void save() const;
    void pushCookies();
    void flushCookies();
    void refresh();

    QWebEngineProfile *m_profile;
    BrowserSignIn *m_browser;
    QHash<QByteArray, QNetworkCookie> m_cookies;
    QString m_file;
    QTimer m_settle;
    QPointer<QWidget> m_window;
    QPointer<QWebEnginePage> m_flush;
    QString m_pageId;
    bool m_clearing = false; // the web cache is being emptied
    bool m_ready = false;
    bool m_signedIn = false;
};
