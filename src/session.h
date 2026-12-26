#pragma once
#include <QHash>
#include <QNetworkCookie>
#include <QObject>
#include <QPointer>
#include <QTimer>

class QWebEngineProfile;
class QWidget;

// The web profile shared by the hidden player and the sign-in window. Its cookie jar is the session:
// the app keeps no copy of the cookies and never sees the password.
class Session : public QObject {
    Q_OBJECT
public:
    explicit Session(QObject *parent = nullptr);

    QWebEngineProfile *profile() const { return m_profile; }
    bool isReady() const { return m_ready; }
    bool isSignedIn() const { return m_signedIn; }

    QByteArray cookieHeader() const; // live cookies for music.youtube.com
    QByteArray sapisid() const;

    QString pageId() const { return m_pageId; } // brand account, empty for the personal profile
    void setPageId(const QString &pageId);

    void openSignIn();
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

private:
    void settle();
    void refresh();
    void openWindow(const QUrl &url, bool isSignIn);

    QWebEngineProfile *m_profile;
    QHash<QByteArray, QNetworkCookie> m_cookies;
    QTimer m_settle;
    QPointer<QWidget> m_window;
    QString m_pageId;
    bool m_ready = false;
    bool m_signedIn = false;
};
