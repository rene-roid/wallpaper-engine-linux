import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: root
    required property var win
    readonly property var item: win.item
    readonly property bool remote: !!item?.remote
    readonly property string editable: item && !remote && !item.problem ? item.id : ""

    Parts.Scroller {
        anchors { fill: parent; topMargin: 14; bottomMargin: 6 }
        inset: 14
        visible: !!root.item; spacing: 6
        Image {
            Layout.fillWidth: true; Layout.preferredHeight: root.remote ? Math.min(width, 280) : 180; asynchronous: true
            source: !root.item ? "" : root.remote ? explorer.thumb(root.item.id, "") : root.item.preview
            fillMode: Image.PreserveAspectFit; sourceSize.height: root.remote ? 0 : 360
            AnimatedImage {
                anchors.fill: parent; fillMode: Image.PreserveAspectFit; asynchronous: true; cache: false
                source: root.remote ? root.item.preview : ""; opacity: status === Image.Ready ? 1 : 0
            }
        }
        Label { Layout.fillWidth: true; text: root.item?.title ?? ""; textFormat: Text.PlainText; wrapMode: Text.Wrap; font { pixelSize: 16; bold: true } }
        Parts.Small {
            Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText
            text: !root.item ? "" : [Style.types[root.item.type], root.item.isPreset ? qsTr("Preset") : "", Style.origins[root.item.origin], root.item.tags.join(", ")]
                                    .filter(x => x).join(" · ")
        }
        Parts.Small {
            Layout.fillWidth: true; wrapMode: Text.Wrap; visible: root.remote; textFormat: Text.PlainText
            text: !root.remote ? "" : [root.item.author ? qsTr("By %1").arg(root.item.author) : "", "★★★★★".slice(0, root.item.stars), qsTr("%1 subscribers").arg(Style.count(root.item.subs)),
                  (root.item.size / 1048576).toFixed(root.item.size < 10485760 ? 1 : 0) + " MB"].filter(x => x).join(" · ")
        }
        Button {
            readonly property bool waiting: !!root.item && explorer.pending.includes(root.item.id)
            Layout.fillWidth: true; visible: root.remote; highlighted: true; enabled: !waiting
            text: waiting ? qsTr("Downloading with Steam…") : qsTr("Download")
            onClicked: explorer.download(root.item.id)
        }
        Button {
            Layout.fillWidth: true; highlighted: true
            visible: !!root.editable && root.win.screens.some(s => root.win.target.includes(s.screen) && s.id !== root.editable)
            text: qsTr("Set on %1").arg(root.win.targetNames)
            onClicked: root.win.apply(root.editable)
        }
        Label { Layout.fillWidth: true; visible: !!root.item?.problem; text: root.item?.problem ?? ""; wrapMode: Text.Wrap; color: Style.danger }
        RowLayout {
            spacing: 0
            Parts.Tool {
                readonly property bool on: !!root.item && backend.favorites.includes(root.item.id)
                visible: !root.remote; text: on ? "★" : "☆"; font.pixelSize: 20; Material.foreground: on ? "#ffc53d" : undefined
                tip: on ? qsTr("Remove from favorites") : qsTr("Add to favorites"); onClicked: backend.toggleFavorite(root.item.id)
            }
            Parts.Tool { icon.name: "folder-open"; tip: qsTr("Open folder"); visible: !root.remote; onClicked: backend.openFolder(root.item.id) }
            Parts.Tool { icon.name: "globe"; tip: qsTr("View on Steam"); visible: root.item?.origin === "Workshop"; onClicked: backend.openWorkshop(root.item.id) }
            Parts.Tool {
                icon.name: "edit-delete"; tip: qsTr("Remove…"); visible: root.win.removable
                enabled: !explorer.removing.includes(root.win.current); onClicked: root.win.askRemove()
            }
        }
        Label { Layout.fillWidth: true; visible: root.remote && !!text; text: root.item?.description ?? ""; textFormat: Text.PlainText; wrapMode: Text.Wrap; font.pixelSize: 12 }
        Repeater {   // rebuilt for each wallpaper
            model: root.editable ? [root.editable] : []
            Options { required property string modelData; wid: modelData; item: root.item; screen: root.win.screens.find(s => root.win.target.includes(s.screen)) ?? null }
        }
        Item { implicitHeight: 6 }
    }
    Parts.Small { anchors.centerIn: parent; visible: !root.item; text: qsTr("Choose a wallpaper") }
}
