#pragma once
#include <QObject>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

// The user's choices. Each property is stored under app/<name> as soon as it changes.
class Settings : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString language MEMBER language NOTIFY changed)
    Q_PROPERTY(QString startPage MEMBER startPage NOTIFY changed)
    Q_PROPERTY(QString lastPage MEMBER lastPage NOTIFY changed)
    Q_PROPERTY(bool showTray MEMBER showTray NOTIFY changed)
    Q_PROPERTY(QString trayIcon MEMBER trayIcon NOTIFY changed)
    Q_PROPERTY(bool closeToTray MEMBER closeToTray NOTIFY changed)
    Q_PROPERTY(bool trayClickToggles MEMBER trayClickToggles NOTIFY changed)
    Q_PROPERTY(bool alwaysOnTop MEMBER alwaysOnTop NOTIFY changed)
    Q_PROPERTY(bool artworkColors MEMBER artworkColors NOTIFY changed)
    Q_PROPERTY(bool resumeOnStart MEMBER resumeOnStart NOTIFY changed)
    Q_PROPERTY(bool showDislike MEMBER showDislike NOTIFY changed)
    Q_PROPERTY(bool notifications MEMBER notifications NOTIFY changed)
    Q_PROPERTY(bool karaoke MEMBER karaoke NOTIFY changed)
    Q_PROPERTY(bool sidebarCollapsed MEMBER sidebarCollapsed NOTIFY changed)
    Q_PROPERTY(bool timeLeft MEMBER timeLeft NOTIFY changed)
public:
    explicit Settings(QObject *parent = nullptr);
    static Settings *create(QQmlEngine *, QJSEngine *); // the one main() made

    QString language; // empty follows the system
    QString startPage = QStringLiteral("home"); // home, explore, library or last
    QString lastPage = QStringLiteral("home");
    bool showTray = true;
    QString trayIcon; // original, light or dark; empty is automatic, to suit the panel or colour scheme
    bool closeToTray = true;
    bool trayClickToggles = false;
    bool alwaysOnTop = false;
    bool artworkColors = true;
    bool resumeOnStart = true;
    bool showDislike = true;
    bool notifications = false;
    bool karaoke = false;
    bool sidebarCollapsed = false;
    bool timeLeft = false;

signals:
    void changed();

private:
    void save() const;
    static inline Settings *s_instance = nullptr;
};
