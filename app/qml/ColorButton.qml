import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs

Button {
    id: root
    property color value
    signal picked(color c)
    implicitWidth: 54; implicitHeight: 34
    Accessible.name: qsTr("Choose color")
    background: Rectangle {
        anchors { fill: parent; margins: 4 }
        radius: 4; border { width: root.visualFocus ? 2 : 1; color: root.visualFocus ? Style.accent : Style.dim } color: root.value
    }
    onClicked: { dialog.selectedColor = value; dialog.open(); }
    ColorDialog { id: dialog; onAccepted: { root.value = selectedColor; root.picked(selectedColor); } }
}
