import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

QtObject {
    component Small: Label { color: Style.dim; font.pixelSize: 12 }

    component Heading: Label {
        color: Style.dim; font { pixelSize: 11; bold: true; capitalization: Font.AllUppercase; letterSpacing: .5 }
        Layout.topMargin: Style.gap; Layout.bottomMargin: 2
    }

    // Material's own modal overlay lightens the window instead of darkening it.
    component Shade: Rectangle { color: "#99000000" }

    component Tool: ToolButton {
        property string tip
        Accessible.name: tip
        ToolTip.text: tip; ToolTip.visible: hovered; ToolTip.delay: 500
    }

    component Chip: AbstractButton {
        id: chip
        leftPadding: 10; rightPadding: 10; implicitHeight: 26
        contentItem: Label {
            text: chip.text; font.pixelSize: 12; verticalAlignment: Text.AlignVCenter
            color: chip.checked ? "white" : Style.dark ? "#d5dae1" : "#2b323c"
        }
        background: Rectangle {
            radius: 13; color: chip.checked ? Style.accent : chip.hovered ? Style.line : "transparent"
            border { width: chip.visualFocus ? 2 : chip.checked ? 0 : 1; color: chip.visualFocus ? Style.accent : Style.line }
        }
    }

    component Bar: ScrollBar {
        id: bar
        padding: 2; minimumSize: .06
        background: null
        contentItem: Rectangle {
            implicitWidth: bar.hovered || bar.pressed ? 7 : 4; radius: width / 2
            color: bar.pressed ? Style.accent : Style.dim; opacity: bar.size >= 1 ? 0 : bar.hovered || bar.pressed ? .9 : .45
        }
    }

    component Wheel: WheelHandler {
        id: wheel
        required property Flickable view
        property real step: 200
        readonly property NumberAnimation glide: NumberAnimation {
            target: wheel.view; property: "contentY"; duration: 160; easing.type: Easing.OutCubic
        }
        function bounded(y) { return Math.max(view.originY, Math.min(y, view.originY + Math.max(0, view.contentHeight - view.height))); }
        function jump(y) { glide.stop(); view.contentY = bounded(y); }
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: e => {
            const speed = Style.ui.scrollSpeed;
            // On Wayland every wheel claims to be a touchpad; only a real one tells when the gesture starts and ends.
            if (e.phase !== Qt.NoScrollPhase) { jump(view.contentY - e.pixelDelta.y * 1.5 * speed); return; }
            glide.to = bounded((glide.running ? glide.to : view.contentY)
                               - e.angleDelta.y / 120 * step * speed * Application.styleHints.wheelScrollLines / 3);
            glide.restart();
        }
    }

    // A column that scrolls, with the scroll bar in its own strip instead of over the content.
    component Scroller: Flickable {
        id: flick
        default property alias content: column.data
        property alias spacing: column.spacing
        property real maximumWidth: Infinity
        property real inset: 0   // left margin inside the clipped area, for the halo of check boxes
        readonly property real gutter: 14
        function jump(y) { wheel.jump(y); }
        contentWidth: width; contentHeight: column.implicitHeight
        clip: true; boundsBehavior: Flickable.StopAtBounds; acceptedButtons: Qt.NoButton
        ScrollBar.vertical: Bar {}
        ColumnLayout {
            id: column
            width: Math.min(flick.width - flick.gutter - flick.inset, flick.maximumWidth)
            x: flick.inset + Math.max(0, (flick.width - flick.gutter - flick.inset - width) / 2)
        }
        Wheel { id: wheel; view: flick }
        Connections {
            target: flick.Window.window
            function onActiveFocusItemChanged() {
                const item = flick.Window.activeFocusItem;
                if (item?.focusReason !== Qt.TabFocusReason && item?.focusReason !== Qt.BacktabFocusReason) return;
                for (let p = item; p; p = p.parent) if (p === column) {
                    const y = item.mapToItem(column, 0, 0).y;
                    if (y < flick.contentY || y + item.height > flick.contentY + flick.height) flick.jump(y - flick.height / 3);
                }
            }
        }
    }

    // A number that can be clicked and typed over. `show` adds its unit.
    component Value: TextField {
        id: field
        property real value
        property real from
        property real to
        property var show: v => v
        signal entered(real value)
        text: show(value)
        implicitWidth: 56; implicitHeight: 26; padding: 4; rightPadding: 5
        horizontalAlignment: Text.AlignRight; font.pixelSize: 12; color: activeFocus ? palette.text : Style.dim
        background: Rectangle {
            radius: 4; color: field.activeFocus || field.hovered ? Style.well : "transparent"
            border { width: field.activeFocus ? 1 : 0; color: Style.accent }
        }
        onActiveFocusChanged: if (activeFocus) selectAll()
        onEditingFinished: {
            const typed = parseFloat(text.replace(",", "."));
            if (text !== show(value) && !isNaN(typed)) entered(Math.max(from, Math.min(to, typed)));
            text = Qt.binding(() => show(value));
        }
        Keys.onEscapePressed: { text = Qt.binding(() => show(value)); focus = false; }
    }

    component SliderRow: RowLayout {
        property alias label: name.text
        property alias slider: slider
        property alias from: slider.from
        property alias to: slider.to
        property alias step: slider.stepSize
        property alias value: slider.value
        property var show: v => Number(v.toFixed(1)) + " %"
        property real rest: NaN       // dragging near this value lands on it
        signal moved(real value)      // while dragging
        signal chosen(real value)     // on release or key press
        Layout.fillWidth: true; spacing: 8
        Label { id: name; Layout.preferredWidth: 84; wrapMode: Text.Wrap; opacity: parent.enabled ? 1 : .5 }
        Slider {
            id: slider
            Layout.fillWidth: true; Layout.minimumWidth: 60; Layout.preferredHeight: 36; Accessible.name: name.text
            onMoved: { parent.moved(Math.abs(value - parent.rest) < 3 ? parent.rest : value); if (!pressed) parent.chosen(value); }
            onPressedChanged: if (!pressed) parent.chosen(value)
        }
        Value {
            value: slider.value; from: slider.from; to: slider.to; show: parent.show; Accessible.name: name.text
            onEntered: v => { parent.moved(v); parent.chosen(v); }
        }
    }

    component Toast: Rectangle {
        id: toast
        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; bottomMargin: 22 }
        z: 10; radius: 6; opacity: 0; visible: opacity > 0
        width: Math.min(message.implicitWidth + 32, parent.width - 60); height: message.height + 20
        Behavior on opacity { NumberAnimation { duration: 160 } }
        Label { id: message; anchors.centerIn: parent; width: Math.min(implicitWidth, toast.parent.width - 92); wrapMode: Text.Wrap; color: "white" }
        Timer { id: hide; interval: 4500; onTriggered: toast.opacity = 0 }
        Connections {
            target: backend
            function onMessage(text, error) { message.text = text; toast.color = error ? "#8c3526" : "#2b4b6f"; toast.opacity = 1; hide.restart(); }
        }
    }
}
