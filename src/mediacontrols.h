#pragma once
#include <QObject>

class App;
class Player;
class QWindow;

// System media controls: MPRIS on Linux, System Media Transport Controls on Windows.
// Gives media keys, the desktop's media widget and lock-screen controls.
class MediaControls : public QObject {
    Q_OBJECT
public:
    static MediaControls *create(App *app, Player *player, QWindow *window, QObject *parent);

signals:
    void raiseRequested();
    void quitRequested();

protected:
    using QObject::QObject;
};
