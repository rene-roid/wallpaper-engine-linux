import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var win

    component Check: CheckBox {
        property string key
        checked: !root.win.view.hidden[key]
        onToggled: root.win.toggleFilter(key, checked)
        topPadding: 0; bottomPadding: 0; leftPadding: 0
        Layout.fillWidth: true; Layout.preferredHeight: 30
    }

    Parts.Scroller {
        anchors { fill: parent; topMargin: 6; bottomMargin: 6 }
        inset: 14
        spacing: 0
        Button {
            text: qsTr("Clear filters"); flat: true; Layout.fillWidth: true
            enabled: root.win.filterCount > 0
            onClicked: root.win.setView({ hidden: root.win.defaultHidden, tag: "", favorites: false })
        }
        CheckBox {
            visible: !root.win.exploring; topPadding: 0; bottomPadding: 0; leftPadding: 0; Layout.preferredHeight: 30
            text: qsTr("Only favorites (%1)").arg(backend.favorites.length); checked: root.win.view.favorites
            onToggled: root.win.setView({ favorites: checked })
        }
        Parts.Heading { text: qsTr("Type") }
        Repeater {
            model: ["scene", "video", "web"]
            Check { required property string modelData; key: "type:" + modelData; text: Style.types[modelData] }
        }
        Parts.Heading { text: qsTr("Source"); visible: !root.win.exploring }
        Repeater {
            model: ["Workshop", "Official", "Local"]
            Check { required property string modelData; key: "origin:" + modelData; text: Style.origins[modelData]; visible: !root.win.exploring }
        }
        Parts.Heading { text: qsTr("Age rating") }
        Check { key: "rating:Everyone"; text: qsTr("Everyone") }
        Check { key: "rating:Questionable"; text: qsTr("Questionable") }
        Check { key: "rating:Mature"; text: qsTr("Mature") }
        Parts.Heading { text: qsTr("Tag"); Layout.bottomMargin: 6 }
        Flow {
            Layout.fillWidth: true; Layout.bottomMargin: 12; spacing: 6
            Repeater {
                model: root.win.tags
                Parts.Chip {
                    required property string modelData
                    text: modelData; checked: root.win.view.tag === modelData
                    onClicked: root.win.setView({ tag: checked ? "" : modelData })
                }
            }
        }
    }
}
