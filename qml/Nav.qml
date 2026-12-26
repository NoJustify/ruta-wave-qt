pragma Singleton
import QtQuick
import RutaWave.Core

// Where the user is: a history of routes, plus requests that any row or menu can raise.
QtObject {
    id: root
    property bool ready: false        // the session is restored, pages may load
    property int index: -1
    readonly property ListModel history: ListModel {} // { route: JSON, title }
    readonly property var current: { index; history.count; const e = index >= 0 ? history.get(index) : null; return e ? JSON.parse(e.route) : ({}) }
    readonly property bool canGoBack: index > 0 || playerOpen
    readonly property bool canGoForward: index < history.count - 1
    property bool playerOpen: false
    property string playerTab: "queue"

    signal addRequested(var videoIds)
    signal createRequested(var videoIds)
    signal scrollToTop()

    function open(route, title) {
        playerOpen = false;
        const entry = { page: route.page, browseId: route.browseId ?? "", params: route.params ?? "", query: route.query ?? "" };
        const key = JSON.stringify(entry);
        if (index >= 0 && history.get(index).route === key) { scrollToTop(); return; }
        if (index < history.count - 1) history.remove(index + 1, history.count - index - 1);
        history.append({ route: key, title: title ?? "" });
        if (history.count > 20) history.remove(0, history.count - 20);
        index = history.count - 1;
        if (["home", "explore", "library", "podcasts"].includes(route.page)) Settings.lastPage = route.page;
    }
    function go(page) { open({ page: page }) }
    function back() { if (playerOpen) playerOpen = false; else if (index > 0) index -= 1 }
    function forward() { if (canGoForward) { playerOpen = false; index += 1 } }
    function drop(browseId) { // a deleted playlist leaves the history
        for (let i = history.count - 1; i >= 0; --i) {
            if (JSON.parse(history.get(i).route).browseId !== browseId) continue;
            const here = i === index;
            if (i <= index) index -= 1;
            history.remove(i);
            if (here && index < 0) go("home");
        }
    }
    // The main action of an item: open its page, or play what has none.
    function activate(item) {
        if (item.kind === "link") open(App.route(item.target.browseId, item.target.params), item.title);
        else if (item.kind !== "track" && item.kind !== "episode" && item.browseId) open(App.route(item.browseId, item.params));
        else Player.playItem(item);
    }
    function addToPlaylist(ids) { addRequested(ids) }
}
