import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: app
    width: 1360; height: 840
    minimumWidth: 480; minimumHeight: 420
    title: "Wallpaper Engine"
    Material.theme: Style.dark ? Material.Dark : Material.Light
    Material.accent: Style.accent
    Material.background: Style.window
    color: Style.window

    // Breakpoints: three columns, then filters in a drawer, then details in a drawer too.
    readonly property bool filtersDocked: width >= 1180
    readonly property bool detailsDocked: width >= 820
    readonly property bool narrow: width < 820

    property bool exploring: false                  // Workshop tab, or else the library
    readonly property var defaultHidden: exploring ? { "rating:Mature": true } : {}
    property var views: ({
        library: { hidden: {}, tag: "", favorites: false, sort: "title" },
        workshop: { hidden: { "rating:Mature": true }, tag: "", favorites: false, sort: "week" }
    })
    readonly property var view: exploring ? views.workshop : views.library
    readonly property int filterCount: Object.keys(Object.assign({}, view.hidden, defaultHidden)).filter(k => !view.hidden[k] !== !defaultHidden[k]).length
                                       + (view.tag ? 1 : 0) + (view.favorites ? 1 : 0)
    property var visits: ({ library: { text: "", y: 0 }, workshop: { text: "", y: 0 } })
    readonly property alias searchText: search.text

    property var items: JSON.parse(backend.items).map((i, n) => { i.rank = n; return i; })   // sorted by name
    property var found: JSON.parse(explorer.items)
    readonly property var owned: items.reduce((o, i) => { o[i.id] = true; return o; }, {})
    readonly property var screens: backend.screens
    property var target: []                         // selected screen numbers
    readonly property string targetNames: screens.filter(s => target.includes(s.screen)).map(s => s.name).join(", ")
    property string current: ""                     // wallpaper in the details panel
    readonly property var item: items.find(i => i.id === current) ?? found.find(i => i.id === current) ?? null
    readonly property bool removable: !!item && !item.remote && item.origin === "Workshop"
    readonly property var list: exploring ? found : shown

    readonly property var tags: {
        if (exploring) return ["Abstract", "Animal", "Anime", "Cartoon", "CGI", "Cyberpunk", "Fantasy", "Game", "Girls", "Guys",
            "Landscape", "Medieval", "Memes", "MMD", "Music", "Nature", "Pixel art", "Relaxing", "Retro", "Sci-Fi", "Sports",
            "Technology", "Television", "Vehicle", "Unspecified", "Audio responsive", "Media Integration", "Customizable", "3D"];
        const count = {};
        items.forEach(i => i.tags.forEach(t => count[t] = (count[t] || 0) + 1));
        return Object.keys(count).sort((a, b) => count[b] - count[a]);
    }
    readonly property var shown: {
        const words = search.text.toLowerCase().split(/\s+/).filter(w => w), v = views.library;
        const list = items.filter(i =>
            !v.hidden["type:" + i.type] && !v.hidden["rating:" + i.rating] && !v.hidden["origin:" + i.origin]
            && (!v.tag || i.tags.includes(v.tag))
            && (!v.favorites || backend.favorites.includes(i.id))
            && words.every(w => (i.title + " " + i.id + " " + i.tags.join(" ")).toLowerCase().includes(w)));
        // Equal items need the rank: QML does not keep their order.
        if (v.sort === "recent") list.sort((a, b) => b.added - a.added || a.rank - b.rank);
        if (v.sort === "favorited") {   // favorites are kept in the order they were added
            const order = backend.favorites.reduce((o, id, n) => { o[id] = n + 1; return o; }, {});
            list.sort((a, b) => (order[b.id] || 0) - (order[a.id] || 0) || a.rank - b.rank);
        }
        if (v.sort === "type") list.sort((a, b) => a.type.localeCompare(b.type) || a.rank - b.rank);
        return list;
    }

    function screenOf(wid) { return screens.filter(s => s.id === wid).map(s => s.name).join(", "); }
    function setView(changes) {
        views = Object.assign({}, views, { [exploring ? "workshop" : "library"]: Object.assign({}, view, changes) });
        backend.setUi("views", views);
        if (exploring) later.restart();
    }
    function toggleFilter(key, on) {
        const hidden = Object.assign({}, view.hidden);
        if (on) delete hidden[key]; else hidden[key] = true;
        setView({ hidden: hidden });
    }
    function apply(wid) { if (target.length) backend.apply(target, wid); }
    function choose(wid) {
        current = wid;
        if (exploring) { if (!detailsDocked) openDetails(); }
        else if (Style.ui.applyOnClick) apply(wid);
    }
    function open(name) {
        const next = name === "workshop";
        if (next === exploring) return;
        backend.setUi("page", name);
        visits[exploring ? "workshop" : "library"] = { text: search.text, y: gallery.grid.contentY };
        exploring = next;
        const visit = visits[exploring ? "workshop" : "library"];
        search.text = visit.text;
        gallery.sync(); gallery.jump(visit.y);
        if (exploring) query();
    }
    // A text search keeps its own order; it starts with the one of the original app.
    readonly property string sort: exploring && searchText ? view.textSort ?? "top" : view.sort
    function query() {
        const names = { "type:scene": "Scene", "type:video": "Video", "type:web": "Web" };
        explorer.search(search.text, sort, view.tag, Object.keys(view.hidden).map(k => names[k] ?? k.replace("rating:", "")));
    }
    function selectScreen(n) {
        target = [n];
        const s = screens.find(x => x.screen === n);
        if (s && s.id) current = s.id;
    }
    function openSettings() {
        settings.active = true;
        settings.item.raise(); settings.item.requestActivate();
    }
    function openFilters() { filtersDrawer.open(); }
    function openDetails() { detailsDrawer.open(); }
    function openMenu(w) { current = w.id; if (!w.remote) menu.popup(); }
    function askRemove() { confirm.wid = current; confirm.open(); }

    onFiltersDockedChanged: if (filtersDocked) filtersDrawer.close()
    onDetailsDockedChanged: if (detailsDocked) detailsDrawer.close()
    onScreensChanged: {
        target = target.filter(t => screens.some(s => s.screen === t));
        if (!target.length && screens.length) selectScreen(screens[0].screen);
    }
    onClosing: {
        settings.active = false;
        backend.setUi("window", visibility === Window.Maximized
            ? Object.assign({}, backend.ui.window, { maximized: true }) : { width: width, height: height, maximized: false });
    }
    Component.onCompleted: {
        const ui = backend.ui, size = ui.window ?? {};
        if (size.width) { width = size.width; height = size.height; }
        visibility = size.maximized ? Window.Maximized : Window.Windowed;
        if (ui.views) views = Object.assign({}, views, ui.views);
        screensChanged();
        if (ui.page) open(ui.page);
    }

    Timer { id: later; interval: 350; onTriggered: if (app.exploring) app.query() }
    Shortcut { sequences: [StandardKey.Find]; onActivated: search.forceActiveFocus() }
    Shortcut { sequences: [StandardKey.Preferences]; onActivated: app.openSettings() }

    header: Rectangle {
        color: Style.panel; implicitHeight: bar.implicitHeight
        Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 1; color: Style.line }
        GridLayout {
            id: bar
            anchors { left: parent.left; right: parent.right; leftMargin: 8; rightMargin: 8 }
            columns: 4; columnSpacing: Style.gap; rowSpacing: 0
            TabBar {
                Layout.preferredWidth: 220; Material.background: "transparent"
                currentIndex: app.exploring ? 1 : 0
                TabButton { text: qsTr("Library"); onClicked: app.open("library") }
                TabButton { text: qsTr("Workshop"); onClicked: app.open("workshop") }
            }
            TextField {
                id: search
                Layout.row: app.narrow ? 1 : 0; Layout.column: app.narrow ? 0 : 1; Layout.columnSpan: app.narrow ? 4 : 1
                Layout.fillWidth: true; Layout.maximumWidth: app.narrow ? Infinity : 420; Layout.preferredHeight: 36
                Layout.bottomMargin: app.narrow ? 8 : 0; Layout.leftMargin: app.narrow ? 4 : 0; Layout.rightMargin: app.narrow ? 4 : 0
                readonly property string hint: app.exploring ? qsTr("Search the Workshop") : qsTr("Search by name, tag or ID")
                // Material moves the placeholder onto the border when in use, where the header cuts it.
                placeholderText: activeFocus || text ? "" : hint; Accessible.name: hint
                onTextChanged: if (app.exploring) later.restart()
                Keys.onEscapePressed: clear()
            }
            Item { Layout.row: 0; Layout.column: 2; Layout.fillWidth: true; Layout.maximumWidth: app.narrow ? Infinity : app.width - 780 }
            Row {
                Layout.row: 0; Layout.column: 3; Layout.alignment: Qt.AlignRight
                Parts.Tool {
                    readonly property bool muted: backend.settings.MuteAudio
                    icon.name: muted ? "audio-volume-muted" : "audio-volume-high"
                    tip: muted ? qsTr("Turn the sound of wallpapers on") : qsTr("Mute wallpapers")
                    onClicked: backend.setSetting("MuteAudio", !muted)
                }
                Parts.Tool {
                    checkable: true; checked: backend.paused()
                    icon.name: checked ? "media-playback-start" : "media-playback-pause"
                    tip: checked ? qsTr("Resume wallpapers") : qsTr("Pause wallpapers")
                    onToggled: backend.pause(checked)
                }
                Parts.Tool { icon.name: "configure"; tip: qsTr("Settings"); text: app.narrow ? "" : tip; onClicked: app.openSettings() }
            }
        }
    }

    RowLayout {
        anchors.fill: parent; spacing: 0
        Rectangle {
            id: filtersDock
            visible: app.filtersDocked; color: Style.panel; Layout.fillHeight: true; Layout.preferredWidth: Style.sidebar
            Filters { parent: app.filtersDocked ? filtersDock : filtersDrawer.contentItem; anchors.fill: parent; win: app }
        }
        Gallery { id: gallery; Layout.fillWidth: true; Layout.fillHeight: true; win: app }
        Rectangle {
            id: detailsDock
            visible: app.detailsDocked; color: Style.panel; Layout.fillHeight: true
            Layout.preferredWidth: app.width >= 1500 ? 360 : app.width >= 1000 ? 320 : 290
            Details { parent: app.detailsDocked ? detailsDock : detailsDrawer.contentItem; anchors.fill: parent; win: app }
        }
    }
    Loader { id: settings; active: false; sourceComponent: SettingsWindow { win: app; onClosing: settings.active = false } }

    Drawer {
        id: filtersDrawer
        width: Math.min(270, app.width * .85); height: app.height; padding: 0; Material.background: Style.panel; Overlay.modal: Parts.Shade {}
    }
    Drawer {
        id: detailsDrawer
        edge: Qt.RightEdge
        width: Math.min(360, app.width * .9); height: app.height; padding: 0; Material.background: Style.panel; Overlay.modal: Parts.Shade {}
    }

    Menu {
        id: menu; width: 250
        MenuItem { text: qsTr("Set on every screen"); onTriggered: backend.apply(app.screens.map(s => s.screen), app.current) }
        Repeater { model: app.screens; MenuItem { required property var modelData; text: qsTr("Set on %1").arg(modelData.name); onTriggered: backend.apply([modelData.screen], app.current) } }
        MenuItem {
            text: backend.favorites.includes(app.current) ? qsTr("Remove from favorites") : qsTr("Add to favorites")
            onTriggered: backend.toggleFavorite(app.current)
        }
        MenuItem { text: qsTr("Open folder"); onTriggered: backend.openFolder(app.current) }
        MenuItem { text: qsTr("Remove…"); enabled: app.removable; onTriggered: app.askRemove() }
    }

    Dialog {
        id: confirm
        property string wid
        title: qsTr("Remove this wallpaper?"); modal: true; Overlay.modal: Parts.Shade {}
        anchors.centerIn: parent; width: Math.min(440, app.width - 40)
        Label {
            width: parent.width; wrapMode: Text.Wrap; textFormat: Text.PlainText
            text: {
                const i = app.items.find(x => x.id === confirm.wid);
                if (!i) return "";
                const presets = app.items.filter(x => x.isPreset && x.id !== i.id && x.base === i.folder).length, where = app.screenOf(i.id);
                return [qsTr("This cancels your subscription to “%1” and Steam deletes its files from this computer. You can download it again from the Workshop.").arg(i.title),
                        where ? qsTr("It is on %1 now. The wallpaper you had before comes back there.").arg(where) : "",
                        presets ? qsTr("Presets of yours that need it and will stop working: %1.").arg(presets) : ""].filter(x => x).join("\n\n");
            }
        }
        footer: DialogButtonBox {
            Button { text: qsTr("Cancel"); flat: true; focus: true; DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Button { text: qsTr("Remove"); flat: true; Material.foreground: Style.danger; DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole }
        }
        onAccepted: explorer.remove(wid)
    }

    Parts.Toast {}
}
