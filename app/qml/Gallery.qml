import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property var win
    readonly property alias grid: grid
    spacing: 0

    function sync() { rows.sync(); grid.forceLayout(); }
    function jump(y) { wheel.jump(y); }

    Flow {
        Layout.fillWidth: true; Layout.margins: Style.gap; Layout.bottomMargin: 4; spacing: Style.gap
        Repeater {
            model: root.win.screens
            AbstractButton {
                id: mon
                required property var modelData
                readonly property var wall: root.win.items.find(i => i.id === modelData.id)
                readonly property bool active: root.win.target.includes(modelData.screen)
                height: root.win.height < 640 ? 54 : 84; width: height * modelData.width / modelData.height
                Accessible.name: qsTr("Screen %1").arg(modelData.name)
                onClicked: root.win.selectScreen(modelData.screen)
                background: Rectangle {
                    color: Style.well; radius: 6
                    border { width: mon.active || mon.visualFocus ? 3 : 1; color: mon.active || mon.visualFocus ? Style.accent : Style.line }
                    Image {
                        anchors { fill: parent; margins: 3 }
                        asynchronous: true; fillMode: Image.PreserveAspectCrop; sourceSize.height: 180
                        source: mon.wall?.preview ?? ""; opacity: .75
                    }
                }
                contentItem: Item {
                    Label {
                        anchors.centerIn: parent; text: mon.modelData.name + (mon.modelData.rotating ? "  ⟳" : "")
                        font.bold: true; color: "white"; style: Text.Outline; styleColor: "black"
                    }
                }
            }
        }
        Column {
            CheckBox {
                text: qsTr("Same wallpaper on every screen"); visible: root.win.screens.length > 1
                topPadding: 0; bottomPadding: 0; height: 28
                checked: root.win.target.length > 1
                onToggled: checked ? root.win.target = root.win.screens.map(s => s.screen) : root.win.selectScreen(root.win.screens[0].screen)
            }
            CheckBox {
                readonly property bool rotating: root.win.screens.some(s => root.win.target.includes(s.screen) && s.rotating)
                text: qsTr("Rotate favorites every %1 min").arg(backend.settings.SwitchTimer)
                topPadding: 0; bottomPadding: 0; height: 28
                checked: rotating
                onClicked: { const on = checked; checked = Qt.binding(() => rotating); backend.rotate(root.win.target, on); }
            }
            Button {
                text: qsTr("Remove from screen"); flat: true; height: 32; topInset: 0; bottomInset: 0; topPadding: 0; bottomPadding: 0
                enabled: root.win.screens.some(s => root.win.target.includes(s.screen) && s.id)
                ToolTip.text: qsTr("Brings back the wallpaper Plasma had before"); ToolTip.visible: hovered; ToolTip.delay: 500
                onClicked: backend.restore(root.win.target)
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true; Layout.leftMargin: Style.gap; Layout.rightMargin: Style.gap; spacing: 8
        Button {
            visible: !root.win.filtersDocked; flat: true; icon.name: "view-filter"
            text: root.win.filterCount ? qsTr("Filters (%1)").arg(root.win.filterCount) : qsTr("Filters")
            onClicked: root.win.openFilters()
        }
        Parts.Small {
            Layout.fillWidth: true; elide: Text.ElideRight; leftPadding: root.win.filtersDocked ? 4 : 0
            text: root.win.exploring ? [explorer.total ? qsTr("%1 wallpapers").arg(Style.count(explorer.total)) : "",
                                        explorer.partial ? qsTr("Open Steam to see every mature one") : ""].filter(x => x).join(" · ")
                                     : qsTr("%1 of %2").arg(root.win.shown.length).arg(root.win.items.length)
        }
        Slider {
            visible: root.width > 640; Layout.preferredWidth: 110; Accessible.name: qsTr("Thumbnail size")
            from: 120; to: 320; value: Style.ui.thumbSize; onMoved: backend.setUi("thumbSize", Math.round(value))
            ToolTip.text: Accessible.name; ToolTip.visible: hovered; ToolTip.delay: 500
        }
        ComboBox {
            id: sort
            Layout.preferredWidth: 176; Layout.preferredHeight: 36; textRole: "t"; valueRole: "v"
            Accessible.name: qsTr("Sort by")
            model: root.win.exploring
                   ? [...(root.win.searchText ? [{ t: qsTr("Relevance"), v: "relevance" }] : []), { t: qsTr("Top rated"), v: "top" },
                      { t: qsTr("Popular this week"), v: "week" }, { t: qsTr("Popular this month"), v: "month" }, { t: qsTr("Popular this year"), v: "year" },
                      { t: qsTr("Most subscribed"), v: "subs" }, { t: qsTr("Newest"), v: "recent" }, { t: qsTr("Recently updated"), v: "updated" }]
                   : [{ t: qsTr("Name"), v: "title" }, { t: qsTr("Download date"), v: "recent" }, { t: qsTr("Date favorited"), v: "favorited" }, { t: qsTr("Type"), v: "type" }]
            currentIndex: model.findIndex(m => m.v === root.win.sort)
            onActivated: root.win.setView({ [root.win.exploring && root.win.searchText ? "textSort" : "sort"]: currentValue })
        }
    }

    // One empty row per wallpaper: another page only adds rows, so the view does not jump.
    ListModel {
        id: rows
        function sync() {
            const n = root.win.list.length;
            if (count > n) remove(n, count - n);
            while (count < n) append({});
        }
    }
    Connections { target: root.win; function onListChanged() { rows.sync(); } }
    Component.onCompleted: rows.sync()

    GridView {
        id: grid
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.leftMargin: Style.gap - 4; Layout.topMargin: 4
        clip: true; focus: true; activeFocusOnTab: true
        readonly property int columns: Math.max(2, Math.floor((width - 14) / Style.ui.thumbSize))
        cellWidth: Math.floor((width - 14) / columns); cellHeight: cellWidth + 4
        cacheBuffer: 900; reuseItems: true
        boundsBehavior: Flickable.StopAtBounds
        model: rows; currentIndex: -1
        ScrollBar.vertical: Parts.Bar {}
        Keys.onReturnPressed: if (root.win.list[currentIndex]) root.win.choose(root.win.list[currentIndex].id)
        Keys.onSpacePressed: if (root.win.list[currentIndex]) root.win.current = root.win.list[currentIndex].id
        onContentYChanged: if (root.win.exploring && contentY + 5 * height > contentHeight && !explorer.error) explorer.more()
        Parts.Wheel { id: wheel; view: grid; step: Math.min(grid.cellHeight * 2.25, grid.height * .8) }

        delegate: Item {
            id: cell
            required property int index
            readonly property var w: root.win.list[index] ?? null
            readonly property bool favorite: !!w && backend.favorites.includes(w.id)
            readonly property string note: !w ? "" : w.problem ? qsTr("Not supported")
                : root.win.screenOf(w.id) || (explorer.removing.includes(w.id) ? qsTr("Removing…") : !w.remote ? ""
                : explorer.pending.includes(w.id) ? qsTr("Downloading…") : root.win.owned[w.id] ? qsTr("In your library") : "")
            property string thumb
            onWChanged: thumb = !w ? "" : w.remote ? explorer.thumb(w.id, w.preview) : w.preview
            Connections {
                target: explorer; enabled: !!cell.w?.remote
                function onThumbReady(wid, path) { if (cell.w && cell.w.id === wid) cell.thumb = path; }
            }
            width: grid.cellWidth; height: grid.cellHeight
            Rectangle {
                anchors { fill: parent; margins: 4 }
                radius: 6; clip: hover.hovered; color: Style.well
                Image {
                    anchors { fill: parent; margins: 2 }
                    asynchronous: true; sourceSize.width: grid.cellWidth > 230 ? 360 : 260; fillMode: Image.PreserveAspectCrop
                    source: cell.thumb
                    scale: hover.hovered ? 1.04 : 1
                    Behavior on scale { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                }
                // Animated previews are only decoded under the pointer.
                Loader {
                    anchors { fill: parent; margins: 2 }
                    active: Style.ui.animate && hover.hovered && !!cell.w && !cell.w.remote && cell.w.animated && !!cell.w.preview
                    sourceComponent: AnimatedImage {
                        source: cell.w?.preview ?? ""; asynchronous: true; cache: false
                        fillMode: Image.PreserveAspectCrop; scale: 1.04
                        opacity: status === Image.Ready ? 1 : 0
                    }
                }
                Rectangle {
                    visible: Style.ui.titles || hover.hovered || !cell.thumb
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 2 }
                    height: 40; color: "#c0101216"
                    Label {
                        anchors { fill: parent; margins: 3 }
                        text: cell.w?.title ?? ""; font.pixelSize: 12; color: "white"
                        textFormat: Text.PlainText; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight
                        verticalAlignment: Text.AlignVCenter; horizontalAlignment: Text.AlignHCenter
                    }
                }
                Rectangle {
                    visible: !!cell.note
                    anchors { top: parent.top; left: parent.left; margins: 6 }
                    radius: 4; color: cell.w?.problem ? "#b3452f" : Style.accent
                    width: badge.implicitWidth + 12; height: 20
                    Label { id: badge; anchors.centerIn: parent; text: cell.note; font { pixelSize: 11; bold: true } color: "white" }
                }
                Label { visible: cell.favorite; anchors { top: parent.top; right: parent.right; margins: 6 } text: "★"; color: "#ffd257"; font.pixelSize: 18; style: Text.Outline; styleColor: "black" }
                Rectangle {
                    anchors.fill: parent; color: "transparent"; radius: 6; border.width: 2
                    border.color: cell.w && cell.w.id === root.win.current ? Style.accent
                                  : grid.activeFocus && grid.currentIndex === cell.index ? Style.dim : "transparent"
                }
                HoverHandler { id: hover }
                TapHandler {
                    onTapped: { grid.currentIndex = cell.index; grid.forceActiveFocus(); root.win.choose(cell.w.id); }
                    onDoubleTapped: if (!Style.ui.applyOnClick) root.win.apply(cell.w.id)
                }
                TapHandler { acceptedButtons: Qt.RightButton; onTapped: root.win.openMenu(cell.w) }
                Accessible.role: Accessible.Button; Accessible.name: cell.w?.title ?? ""
            }
        }
        Label {
            anchors.centerIn: parent; width: parent.width - 40; visible: !grid.count && !explorer.busy
            color: Style.dim; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
            text: root.win.exploring ? explorer.error || qsTr("No Workshop wallpaper matches.")
                  : backend.hasLibrary ? qsTr("No wallpaper matches the filters.")
                                       : qsTr("Wallpaper Engine was not found in your Steam libraries.\nInstall it from Steam and open this app again.")
        }
        Button {
            visible: root.win.exploring && !!explorer.error && !explorer.busy; text: qsTr("Try again")
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 20 }
            onClicked: explorer.more()
        }
        BusyIndicator {
            running: root.win.exploring && explorer.busy; visible: running
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 12 }
        }
    }

    // Stands in for the details panel when there is no room for it.
    Rectangle {
        visible: !root.win.detailsDocked && !!root.win.item
        Layout.fillWidth: true; implicitHeight: 48; color: Style.panel
        RowLayout {
            anchors { fill: parent; leftMargin: Style.gap; rightMargin: 6 }
            Label { Layout.fillWidth: true; text: root.win.item?.title ?? ""; textFormat: Text.PlainText; elide: Text.ElideRight }
            Button { text: qsTr("Details"); flat: true; onClicked: root.win.openDetails() }
        }
    }
}
