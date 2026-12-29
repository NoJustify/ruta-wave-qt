#pragma once
#include <QNetworkCookie>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QTimer>

#include <functional>

class QJsonArray;
class QSocketNotifier;
class QWebSocket;

// Finds in the browser's network log, fed to it piece by piece, the moment YouTube Music has opened as a page.
class VisitLog {
public:
    bool feed(const QByteArray &data); // true once the page has been answered

private:
    QByteArray m_rest;    // the last line, still being written
    QByteArray m_request; // the page's request, as the log refers to it
};

// Google does not let people sign in inside a browser embedded in another app. So the sign-in happens in the
// user's own browser, in a separate empty profile that belongs to RutaWave. Once the
// session appears there, the window is closed, the session is taken and the profile is deleted. The user's usual profile is never touched.
class BrowserSignIn : public QObject {
    Q_OBJECT
public:
    explicit BrowserSignIn(QObject *parent = nullptr);
    ~BrowserSignIn() override;

    bool isRunning() const { return m_browser; }
    bool start(const QUrl &url); // false: there is no suitable browser
    void cancel(); // closes the window, `finished` is not emitted

    static QString findBrowser();
    static QList<QNetworkCookie> parseCookies(const QJsonArray &cookies); // only YouTube's and Google's

    static bool hasReachedMusic(const QByteArray &history); // the browser's history file

signals:
    void collecting(); // the user is done with the window; `finished` follows
    void finished(const QList<QNetworkCookie> &cookies); // empty: the window was closed without signing in

private:
    QProcess *run(const QStringList &arguments, const std::function<void(QProcess *)> &prepare = {});
    void removeProfile();
    void closeWhenSignedIn();
    void collect();
    void answered(const QByteArray &message);
    void closeChannel();
    void stop();
    void finish(const QList<QNetworkCookie> &cookies);

    QString m_program;
    QString m_dir;
    QPointer<QProcess> m_browser;
    QTimer m_watch;   // looks for the session while the user signs in
    VisitLog m_visits;
    qint64 m_logRead = 0;
#ifdef Q_OS_UNIX
    int m_toBrowser = -1;
    int m_fromBrowser = -1;
    QSocketNotifier *m_notifier = nullptr;
    QByteArray m_answer;
#else
    void connectToBrowser();
    QWebSocket *m_socket = nullptr;
    QTimer m_poll;    // waits for the browser to publish its port
#endif
    QTimer m_timeout; // gives up on a browser that does not answer
};
