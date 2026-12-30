import QtQuick

// A page that shows one catalogue read and its continuations.
ScrollPage {
    id: root
    property var route: ({})
    property bool active: false
    property string operation
    property var args: ({ browseId: route.browseId ?? "", params: route.params ?? "" })
    property string moreOperation
    property string failure: "Couldn't load this page"
    property bool enabledLoad: true
    property var info: null            // the first answer
    property var items: []
    property var shelves: []
    property string more
    property bool moreFailed: false
    readonly property bool loading: request.loading
    readonly property string error: request.error
    signal loaded(var data)

    function load(op, newArgs) {
        rest.cancel();
        moreFailed = false;
        more = "";
        if (op || newArgs) fresh = true; // other content, from its top
        request.run(op ?? operation, newArgs ?? args);
    }
    property bool fresh: true
    function clear() { info = null; items = []; shelves = []; more = "" }
    function reload() { clear(); request.cancel(); rest.cancel(); if (enabledLoad) load() }
    function loadMore() { if (more && !rest.loading && !request.loading && !moreFailed) rest.run(moreOperation, { token: more }) }

    Component.onCompleted: if (enabledLoad) load()
    onNearEnd: loadMore()
    Connections {
        target: App
        function onIdentityChanged() { Qt.callLater(root.reload) }
        function onLanguageChanged() { Qt.callLater(root.reload) } // the answers are in the language too
    }
    Connections { target: Nav; enabled: root.active; function onScrollToTop() { root.contentY = 0 } }

    ApiRequest {
        id: request
        onDone: data => {
            root.info = data;
            root.items = [...(data.items ?? [])];
            root.shelves = [...(data.shelves ?? [])];
            root.more = data.more ?? "";
            if (root.fresh) root.contentY = 0; // a refresh of the same content keeps its place
            root.fresh = false;
            root.loaded(data);
        }
        onFailed: if (root.info) App.toast(App.t(root.failure)) // the old content stays
    }
    ApiRequest {
        id: rest
        onDone: data => {
            const items = [...(data.items ?? [])], shelves = [...(data.shelves ?? [])];
            if (items.length) root.items = root.items.concat(items);
            if (shelves.length) root.shelves = root.shelves.concat(shelves);
            // A portion with nothing new would loop for ever.
            root.more = items.length || shelves.length ? data.more ?? "" : "";
        }
        onFailed: root.moreFailed = true
    }

    // Overlays stay out of the column.
    StateView {
        parent: root
        anchors.centerIn: parent
        loading: request.loading && !root.info
        error: root.info ? "" : request.error
        failure: root.failure
        onRetry: root.load()
    }
    footer: Component { Item {
        width: parent?.width ?? 0
        height: 48
        visible: rest.loading || root.moreFailed
        Spinner { anchors.centerIn: parent; visible: rest.loading; size: 24 }
        PillButton { anchors.centerIn: parent; visible: root.moreFailed; text: App.t("Retry"); onClicked: { root.moreFailed = false; root.loadMore() } }
    } }
}
