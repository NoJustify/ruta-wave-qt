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
    Q_PROPERTY(QString theme MEMBER theme NOTIFY changed)
    Q_PROPERTY(QString themeImage MEMBER themeImage NOTIFY changed)
    Q_PROPERTY(bool themeShowsImage MEMBER themeShowsImage NOTIFY changed)
    Q_PROPERTY(QString themeBase MEMBER themeBase NOTIFY changed)
    Q_PROPERTY(QString themeAccent MEMBER themeAccent NOTIFY changed)
    Q_PROPERTY(int themeShade MEMBER themeShade NOTIFY changed)
    Q_PROPERTY(QString themeText MEMBER themeText NOTIFY changed)
    Q_PROPERTY(bool themeInWidget MEMBER themeInWidget NOTIFY changed)
    Q_PROPERTY(bool resumeOnStart MEMBER resumeOnStart NOTIFY changed)
    Q_PROPERTY(bool showDislike MEMBER showDislike NOTIFY changed)
    Q_PROPERTY(bool notifications MEMBER notifications NOTIFY changed)
    Q_PROPERTY(bool karaoke MEMBER karaoke NOTIFY changed)
    Q_PROPERTY(bool sidebarCollapsed MEMBER sidebarCollapsed NOTIFY changed)
    Q_PROPERTY(bool timeLeft MEMBER timeLeft NOTIFY changed)
public:
    // No default for the parent: QML would then make an instance of its own instead of calling create().
    explicit Settings(QObject *parent);
    static Settings *create(QQmlEngine *, QJSEngine *); // the one main() made

    QString language; // empty follows the system
    QString startPage = QStringLiteral("home"); // home, explore, library or last
    QString lastPage = QStringLiteral("home");
    bool showTray = true;
    QString trayIcon; // original, light or dark; empty is automatic, to suit the panel or colour scheme
    bool closeToTray = true;
    bool trayClickToggles = false;
    bool alwaysOnTop = false;
    QString theme; // a key of App::themes(), or "custom" for the user's own; empty follows the cover
    QString themeBase; // the custom theme: a background and an accent, #rrggbb
    QString themeAccent;
    QString themeImage; // the app's own copy of the picture
    bool themeShowsImage = false; // the picture is the background, not the colour
    int themeShade = -72; // the veil over the picture in percent: dark below zero, light above; the default is in ThemePopup.qml too
    QString themeText; // light or dark; empty suits the background
    bool themeInWidget = true;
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
