import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: root
    required property var win
    readonly property bool narrow: width < 620
    readonly property var sections: [look, performance, display, sound, rotation, maintenance]
    title: qsTr("Settings"); transientParent: win; visible: true
    width: 900; height: 700; minimumWidth: 420; minimumHeight: 360
    Material.theme: Style.dark ? Material.Dark : Material.Light
    Material.accent: Style.accent
    Material.background: Style.window
    color: Style.window

    Shortcut { sequences: [StandardKey.Close]; onActivated: root.close() }

    component Section: ColumnLayout {
        id: section
        property string title
        default property alias content: rows.data
        Layout.fillWidth: true; Layout.topMargin: Style.gap; spacing: 6
        Label { text: section.title; font { pixelSize: 15; bold: true } leftPadding: 4 }
        Rectangle {
            Layout.fillWidth: true; implicitHeight: rows.implicitHeight + 12
            color: Style.panel; radius: 8; border { width: 1; color: Style.line }
            ColumnLayout { id: rows; anchors { fill: parent; margins: 6; leftMargin: 16; rightMargin: 16 } spacing: 0 }
        }
    }

    // Label and description on the left, control on the right; stacked when narrow.
    component Row: GridLayout {
        id: row
        property string label
        property string info
        default property alias content: control.data
        columns: root.narrow ? 1 : 2; columnSpacing: 20; rowSpacing: 2
        Layout.fillWidth: true; Layout.topMargin: 5; Layout.bottomMargin: 5
        ColumnLayout {
            spacing: 1; Layout.fillWidth: true
            Label { text: row.label; Layout.fillWidth: true; wrapMode: Text.Wrap }
            Parts.Small { text: row.info; visible: !!text; Layout.fillWidth: true; wrapMode: Text.Wrap }
        }
        RowLayout { id: control; Layout.preferredWidth: root.narrow ? -1 : 250; Layout.fillWidth: root.narrow; Layout.minimumHeight: 38 }
    }
    component Toggle: Row {
        id: toggle
        property bool on
        signal toggled(bool on)
        columns: 2
        Item { Layout.fillWidth: true }
        Switch { checked: toggle.on; Accessible.name: toggle.label; onToggled: toggle.toggled(checked); rightPadding: 0 }
    }
    component Pick: ComboBox {
        property var value
        signal picked(var value)
        textRole: "t"; valueRole: "v"; Layout.fillWidth: true; Layout.preferredHeight: 38
        currentIndex: model.findIndex(m => m.v === value)
        onActivated: picked(currentValue)
    }
    component SettingToggle: Toggle { property string key; on: backend.settings[key]; onToggled: on => backend.setSetting(key, on) }
    component SettingPick: Pick { property string key; value: backend.settings[key]; onPicked: v => backend.setSetting(key, v) }
    component SettingNumber: SpinBox { property string key; editable: true; Layout.fillWidth: true; value: backend.settings[key]; onValueModified: backend.setSetting(key, value) }
    component UiToggle: Toggle { property string key; on: Style.ui[key]; onToggled: on => backend.setUi(key, on) }
    component Range: Slider {
        id: range
        property var show: v => v
        signal picked(real value)
        Layout.fillWidth: true
        onMoved: if (!pressed) picked(value)
        onPressedChanged: if (!pressed) picked(value)
        Parts.Value { parent: range.parent; value: range.value; from: range.from; to: range.to; show: range.show; onEntered: v => range.picked(v) }
    }

    RowLayout {
        anchors.fill: parent; spacing: 0
        Rectangle {
            visible: root.width >= 800; color: Style.panel
            Layout.fillHeight: true; Layout.preferredWidth: Style.sidebar
            Column {
                anchors { fill: parent; margins: 8 }
                Repeater {
                    model: root.sections
                    ItemDelegate {
                        required property var modelData
                        width: parent.width; height: 38; text: modelData.title
                        onClicked: page.jump(modelData.y - 4)
                    }
                }
            }
        }

        Parts.Scroller {
            id: page
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.leftMargin: 14
            maximumWidth: 760; spacing: 0

            Section {
                id: look
                title: qsTr("General")
                Row {
                    label: qsTr("Language")
                    Pick { value: Style.ui.language; model: [{ t: "English", v: "en" }, { t: "Español", v: "es" }]; onPicked: v => backend.setUi("language", v) }
                }
                Row {
                    label: qsTr("Theme")
                    Pick { value: Style.ui.theme; model: [{ t: qsTr("Dark"), v: "dark" }, { t: qsTr("Light"), v: "light" }, { t: qsTr("Same as the system"), v: "system" }]; onPicked: v => backend.setUi("theme", v) }
                }
                Row {
                    label: qsTr("Accent color")
                    Item { Layout.fillWidth: !root.narrow }
                    Repeater {
                        model: ["#3f9cff", "#8b6cff", "#e0559a", "#e8590c", "#2f9e44", "#0c8599"]
                        AbstractButton {
                            id: swatch
                            required property string modelData
                            implicitWidth: 28; implicitHeight: 28; checked: Style.ui.accent === modelData
                            Accessible.name: qsTr("Accent color %1").arg(modelData)
                            onClicked: backend.setUi("accent", modelData)
                            background: Rectangle {
                                radius: 14; color: swatch.modelData
                                border { width: swatch.checked || swatch.visualFocus ? 3 : 0; color: Style.dark ? "white" : "#1b1f26" }
                            }
                        }
                    }
                    ColorButton { value: Style.accent; implicitWidth: 42; onPicked: c => backend.setUi("accent", String(c)) }
                }
                Row {
                    label: qsTr("Thumbnail size")
                    Range { from: 120; to: 320; stepSize: 10; value: Style.ui.thumbSize; show: v => Math.round(v) + " px"; onPicked: v => backend.setUi("thumbSize", Math.round(v)) }
                }
                Row {
                    label: qsTr("Scroll speed"); info: qsTr("Mouse wheel and touchpad, everywhere in the app")
                    Range { from: .5; to: 3; stepSize: .25; value: Style.ui.scrollSpeed; show: v => v.toFixed(2) + "×"; onPicked: v => backend.setUi("scrollSpeed", v) }
                }
                UiToggle { key: "titles"; label: qsTr("Always show titles"); info: qsTr("When off, a title appears when you point at its wallpaper") }
                UiToggle { key: "animate"; label: qsTr("Animate previews"); info: qsTr("Plays the preview you point at") }
                UiToggle { key: "applyOnClick"; label: qsTr("Set wallpapers with one click"); info: qsTr("When off, one click selects and two clicks set") }
            }

            Section {
                id: performance
                title: qsTr("Performance")
                Row { label: qsTr("Frames per second"); info: qsTr("Scenes only; lower uses less power"); SettingNumber { key: "Fps"; from: 5; to: 240 } }
                Row {
                    label: qsTr("Render resolution"); info: qsTr("Scenes only; lower is faster and softer")
                    SettingPick { key: "RenderScale"; model: [{ t: qsTr("Full"), v: 100 }, { t: "75 %", v: 75 }, { t: "50 %", v: 50 }] }
                }
                Row {
                    label: qsTr("Edge smoothing")
                    SettingPick { key: "MsaaMode"; model: [{ t: qsTr("Automatic"), v: 0 }, { t: qsTr("Off"), v: 1 }, { t: "2×", v: 2 }, { t: "4×", v: 4 }] }
                }
                Row {
                    label: qsTr("Pause wallpapers")
                    SettingPick {
                        key: "PauseMode"
                        model: [{ t: qsTr("Never"), v: 0 }, { t: qsTr("Behind a full screen window"), v: 5 }, { t: qsTr("Behind a maximized window"), v: 2 },
                                { t: qsTr("When a window is active"), v: 3 }, { t: qsTr("Window active or maximized"), v: 4 }, { t: qsTr("When any window is open"), v: 1 }]
                    }
                }
                SettingToggle { key: "PauseFilterByScreen"; label: qsTr("Pause each screen separately"); info: qsTr("Only looks at the windows on the same screen"); enabled: backend.settings.PauseMode !== 0 }
                Toggle {
                    label: qsTr("Pause while the screen is locked"); on: backend.settings.ScreenSaverPolicy === 1
                    onToggled: on => backend.setSetting("ScreenSaverPolicy", on ? 1 : 0)
                }
                SettingToggle { visible: backend.hasBattery; key: "PauseOnBatPower"; label: qsTr("Pause on battery power") }
                Row {
                    visible: backend.hasBattery; label: qsTr("Pause below this battery level"); info: qsTr("0 turns it off")
                    SettingNumber { key: "PauseBatPercent"; from: 0; to: 100 }
                }
            }

            Section {
                id: display
                title: qsTr("Display")
                Row {
                    label: qsTr("Default fit"); info: qsTr("Each wallpaper can have its own")
                    SettingPick { key: "DisplayMode"; model: [{ t: qsTr("Fit inside"), v: 0 }, { t: qsTr("Fill the screen"), v: 1 }, { t: qsTr("Stretch"), v: 2 }] }
                }
                Row {
                    label: qsTr("Background color"); info: qsTr("Seen around wallpapers that do not cover the screen")
                    Item { Layout.fillWidth: !root.narrow }
                    ColorButton { value: backend.settings.BackgroundColor; onPicked: c => backend.setSetting("BackgroundColor", String(c)) }
                }
                Row {
                    label: qsTr("Default speed")
                    Range { from: .1; to: 2; stepSize: .1; value: backend.settings.Speed; show: v => v.toFixed(1) + "×"; onPicked: v => backend.setSetting("Speed", Math.round(v * 10) / 10) }
                }
                Row {
                    label: qsTr("Video player"); info: qsTr("Zoom and position need mpv")
                    SettingPick { key: "VideoBackend"; model: [{ t: "mpv", v: 1 }, { t: "Qt Multimedia", v: 0 }] }
                }
                SettingToggle { key: "MpvPowerSaving"; label: qsTr("Power saving for videos"); info: qsTr("Simpler scaling, and no more frames than the limit above"); enabled: backend.settings.VideoBackend === 1 }
            }

            Section {
                id: sound
                title: qsTr("Sound and interaction")
                SettingToggle { key: "MuteAudio"; label: qsTr("Mute all wallpapers") }
                Row {
                    label: qsTr("Default volume"); enabled: !backend.settings.MuteAudio
                    Range { from: 0; to: 100; stepSize: 1; value: backend.settings.Volume; show: v => Math.round(v) + " %"; onPicked: v => backend.setSetting("Volume", Math.round(v)) }
                }
                SettingToggle { key: "SystemAudioCapture"; label: qsTr("React to what is playing"); info: qsTr("Visualizers follow the sound of the computer") }
                SettingToggle { key: "MouseInput"; label: qsTr("React to the mouse") }
            }

            Section {
                id: rotation
                title: qsTr("Favorites rotation")
                Row { label: qsTr("Minutes between wallpapers"); SettingNumber { key: "SwitchTimer"; from: 1; to: 1440 } }
                Row {
                    label: qsTr("Order")
                    Pick { value: Style.ui.shuffle; model: [{ t: qsTr("Random"), v: true }, { t: qsTr("As you added them"), v: false }]; onPicked: v => backend.setUi("shuffle", v) }
                }
                SettingToggle { key: "PlaylistNotifyOnAdvance"; label: qsTr("Notify when the wallpaper changes") }
            }

            Section {
                id: maintenance
                title: qsTr("Maintenance")
                Row {
                    label: qsTr("Original wallpapers"); info: qsTr("Brings back what Plasma had on every screen")
                    Button { text: qsTr("Restore"); Layout.fillWidth: true; onClicked: backend.restore(root.win.screens.map(s => s.screen)) }
                }
                Row { label: qsTr("Workshop thumbnails"); info: qsTr("Kept for 30 days"); Button { text: qsTr("Clear"); Layout.fillWidth: true; onClicked: explorer.clearThumbs() } }
                Row { label: qsTr("Settings and backups"); Button { text: qsTr("Open folder"); Layout.fillWidth: true; onClicked: backend.openConfigFolder() } }
            }
            Item { implicitHeight: Style.gap }
        }
    }

    footer: Rectangle {
        color: Style.panel; implicitHeight: 52
        Rectangle { anchors { left: parent.left; right: parent.right; top: parent.top } height: 1; color: Style.line }
        RowLayout {
            anchors { fill: parent; leftMargin: Style.gap; rightMargin: Style.gap }
            Button { text: qsTr("Reset to defaults"); flat: true; Material.foreground: Style.danger; onClicked: confirm.open() }
            Item { Layout.fillWidth: true }
            Button { text: qsTr("Close"); flat: true; onClicked: root.close() }
        }
    }

    Dialog {
        id: confirm
        title: qsTr("Reset all settings?"); modal: true; Overlay.modal: Parts.Shade {}
        anchors.centerIn: parent; width: Math.min(400, root.width - 40)
        Label { width: parent.width; wrapMode: Text.Wrap; text: qsTr("Every setting in this window goes back to its default. Favorites and the options of each wallpaper stay.") }
        footer: DialogButtonBox {
            Button { text: qsTr("Cancel"); flat: true; focus: true; DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Button { text: qsTr("Reset"); flat: true; Material.foreground: Style.danger; DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole }
        }
        onAccepted: backend.resetSettings()
    }
    Parts.Toast {}
}
