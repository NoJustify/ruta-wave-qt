#pragma once
#include <QMenu>
#include <QSystemTrayIcon>

class App;
class Player;

// Tray icon with the current track and controls; also shows the track-change notifications.
class Tray : public QObject {
    Q_OBJECT
public:
    Tray(App *app, Player *player, QObject *parent = nullptr);

signals:
    void toggleWindow();
    void togglePlayer(); // the small one beside the icon
    void showWindow();
    void quit();

private:
    void refresh();
    void notifyTrack();

    App *m_app;
    Player *m_player;
    QMenu m_menu;
    QSystemTrayIcon m_icon;
    QString m_choice; // the icon setting m_icon shows
    QAction *m_track;
    QAction *m_play;
    QAction *m_next;
    QAction *m_previous;
    QAction *m_show;
    QAction *m_quit;
};
