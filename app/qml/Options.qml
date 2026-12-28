import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import "utils.mjs" as Utils

ColumnLayout {
    id: opts
    required property string wid
    required property var item
    required property var screen
    property var saved: backend.options(wid)
    property var props: backend.properties(wid)
    property var values: props.reduce((o, p) => { o[p.key] = p.value; return o; }, {})
    readonly property real zoom: saved.view_zoom ?? 1
    readonly property real shiftX: saved.view_x ?? 0
    readonly property real shiftY: saved.view_y ?? 0
    readonly property string backdrop: saved.background_color ?? backend.settings.BackgroundColor
    Layout.fillWidth: true; spacing: 4

    function set(changes) { placing.stop(); saved = Object.assign({}, saved, changes); backend.setOptions(wid, changes); }
    function setProp(key, value) { values = Object.assign({}, values, { [key]: value }); backend.setWallpaperProperty(wid, key, value); }
    // The desktop follows the drag, a few times per second.
    function place(changes) { saved = Object.assign({}, saved, changes); if (!placing.running) placing.start(); }
    function savePlace() {
        placing.stop();
        backend.setOptions(wid, { view_zoom: zoom === 1 ? null : zoom, view_x: shiftX || null, view_y: shiftY || null });
    }
    function near(v) { return Math.abs(v) < .015 ? 0 : Math.round(Math.max(-1, Math.min(1, v)) * 1000) / 1000; }
    function reset() {
        placing.stop(); backend.resetOptions(wid);
        saved = Qt.binding(() => backend.options(wid)); props = []; props = backend.properties(wid);
        values = props.reduce((o, p) => { o[p.key] = p.value; return o; }, {});
    }
    Timer { id: placing; interval: 120; onTriggered: opts.savePlace() }
    Component.onDestruction: if (placing.running) savePlace()

    RowLayout {
        Parts.Heading { text: qsTr("Size and position"); Layout.fillWidth: true }
        ResetButton { keys: ["view_zoom", "view_x", "view_y", "display_mode", "background_color"] }
    }
    RowLayout {
        spacing: 8
        Label { text: qsTr("Fit"); Layout.preferredWidth: 84 }
        ComboBox {
            Layout.fillWidth: true; Accessible.name: qsTr("Fit"); model: [qsTr("Fit inside"), qsTr("Fill the screen"), qsTr("Stretch")]
            currentIndex: opts.saved.display_mode ?? backend.settings.DisplayMode; onActivated: i => opts.set({ display_mode: i })
        }
    }
    Rectangle {
        id: pad
        Layout.fillWidth: true; Layout.topMargin: 4
        Layout.preferredHeight: Math.min(220, width * (opts.screen ? opts.screen.height / opts.screen.width : 9 / 16))
        color: opts.backdrop; clip: true; border { width: 1; color: Style.line }
        Image {
            source: opts.item?.preview ?? ""; fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize.width: 360
            width: pad.width * opts.zoom; height: pad.height * opts.zoom
            x: (pad.width - width) / 2 + pad.width * opts.shiftX; y: (pad.height - height) / 2 + pad.height * opts.shiftY
        }
        Rectangle {
            anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; bottomMargin: 6 }
            visible: !drag.active; radius: 9; color: "#b0101216"; width: hint.implicitWidth + 16; height: 18
            Label { id: hint; anchors.centerIn: parent; text: qsTr("Drag to move"); font.pixelSize: 11; color: "white" }
        }
        HoverHandler { cursorShape: drag.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor }
        DragHandler {
            id: drag
            property point from
            target: null; dragThreshold: 2
            onActiveChanged: active ? from = Qt.point(opts.shiftX, opts.shiftY) : opts.savePlace()
            onActiveTranslationChanged: if (active) opts.place({ view_x: opts.near(from.x + activeTranslation.x / pad.width),
                                                                 view_y: opts.near(from.y + activeTranslation.y / pad.height) })
        }
    }
    Parts.SliderRow {
        label: qsTr("Zoom"); from: 50; to: 300; step: 1; rest: 100; value: opts.zoom * 100
        onMoved: v => opts.place({ view_zoom: Math.round(v * 10) / 1000 })
    }
    Parts.SliderRow { label: qsTr("Horizontal"); from: -100; to: 100; step: 1; rest: 0; value: opts.shiftX * 100; onMoved: v => opts.place({ view_x: Math.round(v * 10) / 1000 }) }
    Parts.SliderRow { label: qsTr("Vertical"); from: -100; to: 100; step: 1; rest: 0; value: opts.shiftY * 100; onMoved: v => opts.place({ view_y: Math.round(v * 10) / 1000 }) }
    RowLayout {
        spacing: 8
        Label { text: qsTr("Background color"); Layout.fillWidth: true; wrapMode: Text.Wrap }
        ColorButton { value: opts.backdrop; onPicked: c => opts.set({ background_color: String(c) }) }
    }

    RowLayout {
        Parts.Heading { text: qsTr("Playback"); Layout.fillWidth: true }
        ResetButton { keys: ["volume", "speed"] }
    }
    Parts.SliderRow {
        label: qsTr("Volume"); from: 0; to: 100; step: 1; value: opts.saved.volume ?? backend.settings.Volume
        enabled: !backend.settings.MuteAudio; onChosen: v => opts.set({ volume: Math.round(v) })
    }
    Parts.SliderRow {
        visible: opts.item?.type !== "web"
        label: qsTr("Speed"); from: .1; to: 2; step: .1; value: opts.saved.speed ?? backend.settings.Speed
        show: v => Number(v.toFixed(2)) + "×"; onChosen: v => opts.set({ speed: Math.round(v * 100) / 100 })
    }

    Parts.Heading { text: qsTr("Properties"); visible: opts.props.length > 0 }
    Repeater {
        model: opts.props
        Loader {
            required property var modelData
            Layout.fillWidth: true
            visible: Utils.evaluateCondition(modelData.condition, k => opts.values[k])
            Layout.preferredHeight: visible && item ? item.implicitHeight : 0
            sourceComponent: ({ bool: boolProp, slider: sliderProp, combo: comboProp, color: colorProp, textinput: textProp,
                                file: fileProp, directory: fileProp, scenetexture: fileProp })[modelData.type] ?? labelProp
            onLoaded: item.p = modelData
        }
    }
    Button { text: qsTr("Reset this wallpaper"); flat: true; Layout.fillWidth: true; Layout.topMargin: 6; onClicked: opts.reset() }

    component ResetButton: ToolButton {
        property var keys
        text: qsTr("Reset"); enabled: keys.some(k => (opts.saved[k] ?? null) !== null)
        onClicked: opts.set(keys.reduce((o, k) => { o[k] = null; return o; }, {}))
    }
    component Name: Label { textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.Wrap }

    Component { id: labelProp; Label { property var p: ({}); text: p.text ?? ""; textFormat: Text.PlainText; wrapMode: Text.Wrap; color: Style.dim; font.bold: p.type === "group"; topPadding: 6 } }
    Component {
        id: boolProp
        CheckBox {
            id: box
            property var p: ({})
            text: p.text ?? ""; leftPadding: 0; checked: [true, 1, "1", "true"].includes(p.value); onToggled: opts.setProp(p.key, checked)
            contentItem: Name { text: box.text; leftPadding: box.indicator.width + box.spacing; verticalAlignment: Text.AlignVCenter }
        }
    }
    Component {
        id: sliderProp
        ColumnLayout {
            property var p: ({ min: 0, max: 1, value: 0 }); spacing: 0
            RowLayout {
                Name { text: p.text ?? "" }
                Parts.Value {
                    value: sl.value; from: sl.from; to: sl.to; show: v => String(Number(v.toFixed(2))); Accessible.name: p.text ?? ""
                    onEntered: v => { sl.value = v; opts.setProp(p.key, Number(v.toFixed(4))); }
                }
            }
            Slider {
                id: sl
                Layout.fillWidth: true; from: Number(p.min); to: Number(p.max); value: Number(p.value)
                stepSize: Number(p.step) || (p.fraction ? 0 : 1); Accessible.name: p.text ?? ""
                onPressedChanged: if (!pressed) opts.setProp(p.key, Number(value.toFixed(4)))
                onMoved: if (!pressed) opts.setProp(p.key, Number(value.toFixed(4)))
            }
        }
    }
    Component {
        id: comboProp
        ColumnLayout {
            property var p: ({ options: [] }); spacing: 2
            Name { text: p.text ?? "" }
            ComboBox {
                Layout.fillWidth: true; model: p.options; textRole: "label"; Accessible.name: p.text ?? ""
                currentIndex: p.options.findIndex(o => String(o.value) === String(p.value))
                onActivated: i => opts.setProp(p.key, p.options[i].value)
            }
        }
    }
    Component {
        id: colorProp
        RowLayout {
            property var p: ({})
            Name { text: p.text ?? "" }
            ColorButton {
                value: { const c = String(p.value ?? "1 1 1").split(/\s+/).map(Number); return Qt.rgba(c[0], c[1], c[2], 1); }
                onPicked: c => opts.setProp(p.key, [c.r, c.g, c.b].map(v => v.toFixed(5)).join(" "))
            }
        }
    }
    Component {
        id: textProp
        ColumnLayout {
            property var p: ({}); spacing: 2
            Name { text: p.text ?? "" }
            TextField { Layout.fillWidth: true; text: p.value ?? ""; Accessible.name: p.text ?? ""; onEditingFinished: if (text !== (p.value ?? "")) opts.setProp(p.key, text) }
        }
    }
    Component {
        id: fileProp
        ColumnLayout {
            id: fp
            property var p: ({}); property string path: String(p.value ?? ""); spacing: 2
            Name { text: p.text ?? "" }
            function put(value) { path = value; opts.setProp(p.key, value); }
            RowLayout {
                Parts.Small { text: path.split("/").pop() || qsTr("None"); Layout.fillWidth: true; elide: Text.ElideMiddle }
                ToolButton { text: qsTr("Choose…"); onClicked: { const d = p.type === "directory" ? folderDialog : fileDialog; d.target = fp; d.open(); } }
                ToolButton { text: "✕"; visible: !!path; Accessible.name: qsTr("Clear"); onClicked: put("") }
            }
        }
    }
    FileDialog { id: fileDialog; property var target; onAccepted: target.put(decodeURIComponent(String(selectedFile).replace("file://", ""))) }
    FolderDialog { id: folderDialog; property var target; onAccepted: target.put(decodeURIComponent(String(selectedFolder).replace("file://", ""))) }
}
